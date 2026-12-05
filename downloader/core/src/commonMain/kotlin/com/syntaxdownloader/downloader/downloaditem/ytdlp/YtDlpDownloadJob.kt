package com.syntaxdownloader.downloader.downloaditem.ytdlp

import com.syntaxdownloader.downloader.DownloadManager
import com.syntaxdownloader.downloader.destination.DownloadDestination
import com.syntaxdownloader.downloader.downloaditem.DownloadJob
import com.syntaxdownloader.downloader.downloaditem.DownloadJobExtraConfig
import com.syntaxdownloader.downloader.downloaditem.DownloadJobStatus
import com.syntaxdownloader.downloader.downloaditem.DownloadStatus
import com.syntaxdownloader.downloader.downloaditem.IDownloadItem
import com.syntaxdownloader.downloader.part.PartDownloadStatus
import com.syntaxdownloader.downloader.part.RangedPart
import com.syntaxdownloader.downloader.part.RangedParts
import com.syntaxdownloader.downloader.utils.ExceptionUtils
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.cancel
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.flow.update
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import java.io.File
import kotlin.concurrent.Volatile

class YtDlpDownloadJob(
    override val downloadItem: YtDlpDownloadItem,
    downloadManager: DownloadManager,
    private val toolsManager: YtDlpToolsManager,
) : DownloadJob(
    downloadManager = downloadManager,
) {
    private val listDb by downloadManager::dlListDb
    private val partListDb by downloadManager::partListDb
    private val parts: MutableList<RangedPart> = mutableListOf()
    private lateinit var destination: YtDlpDestination

    private val itemSaveLock = Mutex()
    private val partLock = Mutex()

    @Volatile
    private var activeProcess: Process? = null

    @Volatile
    private var completedStreamsBytes: Long = 0L

    @Volatile
    private var currentStreamBytes: Long = 0L

    @Volatile
    private var lastSavedDownloadItem: YtDlpDownloadItem? = null

    @Volatile
    private var lastSavedParts: List<RangedPart> = emptyList()

    override fun getDestination(): DownloadDestination = destination

    override suspend fun actualBoot() {
        initializeDestination()
        loadPartState()
        completedStreamsBytes = getDownloadedSize()
        currentStreamBytes = 0L
    }

    override fun initializeDestination() {
        val outFile = downloadManager.calculateOutputFile(downloadItem)
        val workDir = File(downloadManager.downloadDataFolder, "ytdlp-$id")
        destination = YtDlpDestination(
            outputFile = outFile,
            workDir = workDir,
        )
    }

    private fun setParts(list: List<RangedPart>) {
        parts.clear()
        list.forEach {
            if (it.isCompleted) {
                it.statusFlow.update { PartDownloadStatus.Completed }
            }
        }
        parts.addAll(list)
    }

    private suspend fun loadPartState() {
        val rangedParts = partLock.withLock {
            partListDb.getParts(id)
        } as? RangedParts
        setParts(rangedParts?.list.orEmpty())
    }

    override suspend fun reset() {
        pause()
        completedStreamsBytes = 0L
        currentStreamBytes = 0L
        setParts(emptyList())
        destination.cleanUpJunkFiles()
        downloadItem.contentLength = IDownloadItem.LENGTH_UNKNOWN
        downloadItem.status = DownloadStatus.Added
        downloadItem.startTime = null
        downloadItem.completeTime = null
        downloadItem.duration = null
        saveState()
        downloadManager.onDownloadItemChange(downloadItem)
    }

    override suspend fun resume() {
        if (isDownloadActive.value) return
        _isDownloadActive.update { true }
        val newScope = newScopeBasedOn(scope).also {
            activeDownloadScope = it
        }
        newScope.launch(Dispatchers.IO) {
            boot()
            if (parts.isNotEmpty() && parts.all { it.isCompleted } && destination.findCompletedFile() != null) {
                onDownloadFinished()
                return@launch
            }
            onDownloadResuming(isFirstAttempt = true)
            try {
                destination.prepareFile {}
                val tools = toolsManager.ensureTools(requireFfmpeg = true)
                ensureActive()

                val part = ensurePrimaryPart()
                part.statusFlow.update { PartDownloadStatus.Connecting }

                downloadItem.status = DownloadStatus.Downloading
                if (downloadItem.startTime == null) {
                    downloadItem.startTime = System.currentTimeMillis()
                }
                saveState()
                onDownloadResumed()
                startAutoSaver()

                runYtDlpProcess(tools, part, newScope)
                ensureActive()

                val finalFile = destination.findCompletedFile()
                    ?: error("yt-dlp finished without producing an output video file.")
                val finalSize = finalFile.length()
                if (finalSize > 0L) {
                    downloadItem.contentLength = finalSize
                    part.from = 0L
                    part.to = finalSize - 1
                    part.current = finalSize
                }
                part.statusFlow.update { PartDownloadStatus.Completed }
                onDownloadFinished()
            } catch (e: Exception) {
                activeProcess?.destroyForcibly()
                activeProcess = null
                parts.forEach {
                    if (!it.isCompleted) {
                        it.statusFlow.update { PartDownloadStatus.IDLE }
                    }
                }
                if (e is CancellationException && !newScope.isActive) {
                    return@launch
                }
                scope.launch {
                    pause(e)
                }
            }
        }.join()
    }

    private fun ensurePrimaryPart(): RangedPart {
        val existing = parts.firstOrNull()
        if (existing != null) {
            return existing
        }
        val initialTo = downloadItem.contentLength
            .takeIf { it > 0L }
            ?.minus(1L)
        val created = RangedPart(
            from = 0L,
            to = initialTo,
            current = 0L,
        )
        parts.add(created)
        return created
    }

    private fun runYtDlpProcess(
        tools: ResolvedYtDlpTools,
        part: RangedPart,
        activeScope: CoroutineScope,
    ) {
        val command = toolsManager.buildDownloadCommand(
            tools = tools,
            credentials = YtDlpDownloadCredentials.from(downloadItem),
            outputTemplate = destination.outputTemplate,
            speedLimitBytesPerSec = downloadItem.speedLimit,
        )
        val process = ProcessBuilder(command)
            .directory(destination.workDir)
            .redirectErrorStream(false)
            .start()
        activeProcess = process

        val stderrLines = mutableListOf<String>()
        val stderrThread = Thread {
            process.errorStream.bufferedReader().useLines { lines ->
                lines.forEach { line ->
                    synchronized(stderrLines) {
                        if (stderrLines.size > 40) stderrLines.removeAt(0)
                        stderrLines.add(line)
                    }
                }
            }
        }.apply {
            isDaemon = true
            start()
        }

        try {
            process.inputStream.bufferedReader().useLines { lines ->
                for (line in lines) {
                    if (!activeScope.isActive) {
                        process.destroyForcibly()
                        throw CancellationException()
                    }
                    handleStdoutLine(line, part)
                }
            }
            val exitCode = process.waitFor()
            stderrThread.join(2_000)
            if (!activeScope.isActive) {
                throw CancellationException()
            }
            if (exitCode != 0) {
                val stderr = synchronized(stderrLines) { stderrLines.joinToString("\n") }
                val message = YtDlpToolsManager.extractYtDlpError(stderr)
                    ?: "yt-dlp failed with exit code $exitCode."
                error(message)
            }
        } finally {
            if (process.isAlive) {
                process.destroyForcibly()
            }
            if (activeProcess === process) {
                activeProcess = null
            }
        }
    }

    private fun handleStdoutLine(line: String, part: RangedPart) {
        if (line.startsWith(YtDlpToolsManager.PROGRESS_PREFIX)) {
            val payload = line.removePrefix(YtDlpToolsManager.PROGRESS_PREFIX)
            val fields = payload.split('|')
            if (fields.size < 5) return

            val downloaded = fields[0].toLongOrNull() ?: 0L
            val totalBytes = fields[1].toLongOrNull()?.takeIf { it > 0L }
            val totalEstimate = fields[2].toLongOrNull()?.takeIf { it > 0L }
            val status = fields[4].trim()

            if (downloaded < currentStreamBytes) {
                completedStreamsBytes += currentStreamBytes
            }
            currentStreamBytes = downloaded

            val totalDone = completedStreamsBytes + currentStreamBytes
            val streamTotal = totalBytes ?: totalEstimate ?: 0L
            val combinedTotal = completedStreamsBytes + streamTotal
            val effectiveTotal = maxOf(downloadItem.contentLength, combinedTotal, totalDone)
            if (effectiveTotal > 0L) {
                downloadItem.contentLength = effectiveTotal
                part.to = effectiveTotal - 1L
            }
            if (downloaded > 0L) {
                part.statusFlow.update { PartDownloadStatus.ReceivingData }
            }
            part.current = totalDone

            if (status.equals("finished", ignoreCase = true)) {
                completedStreamsBytes += currentStreamBytes
                currentStreamBytes = 0L
            }
            return
        }

        if (line.startsWith("[Merger]") || line.startsWith("[Fixup")) {
            _status.update { DownloadJobStatus.PreparingFile(null) }
        }
    }

    override suspend fun pause(throwable: Throwable) {
        boot()
        activeDownloadScope?.cancel()
        activeDownloadScope = null
        activeProcess?.destroyForcibly()
        activeProcess = null
        parts.forEach {
            if (!it.isCompleted) {
                it.statusFlow.update { PartDownloadStatus.IDLE }
            }
        }
        onDownloadCanceled(throwable)
    }

    override suspend fun actualSaveState() {
        saveDownloadItem()
        saveParts()
    }

    override suspend fun actualRestoreState() {
        setParts(lastSavedParts.map { it.copy() })
    }

    private suspend fun saveDownloadItem() {
        itemSaveLock.withLock {
            val copy = downloadItem.copy()
            if (lastSavedDownloadItem == copy) return
            listDb.update(copy)
            lastSavedDownloadItem = copy
        }
    }

    private suspend fun saveParts() {
        partLock.withLock {
            val copy = parts.map { it.copy() }
            if (lastSavedParts == copy) return
            partListDb.setParts(id, RangedParts(copy))
            lastSavedParts = copy
        }
    }

    override fun getDownloadedSize(): Long {
        return parts.sumOf { it.howMuchProceed() }
    }

    fun getParts(): List<RangedPart> = parts.toList()

    override fun reloadSettings() {
        // yt-dlp manages its own connections; speed limit applies on next resume.
    }

    override suspend fun changeConfig(
        updater: (IDownloadItem) -> Unit,
        extraConfig: DownloadJobExtraConfig?,
    ): IDownloadItem {
        boot()
        val previousItem = downloadItem.copy()
        val newItem = previousItem.copy().apply(updater)
        val previousDestination = downloadManager.calculateOutputFile(previousItem)
        val newDestination = downloadManager.calculateOutputFile(newItem)
        val shouldUpdateDestination = previousDestination != newDestination
        if (shouldUpdateDestination) {
            if (isDownloadActive.value) {
                pause()
            }
            destination.moveOutput(newDestination)
        }
        downloadItem.applyFrom(newItem)
        if (shouldUpdateDestination) {
            initializeDestination()
        }
        if (previousItem.link != downloadItem.link && activeDownloadScope?.isActive == true) {
            scope.launch {
                pause()
                resume()
            }
        }
        saveDownloadItem()
        return downloadItem
    }

    override suspend fun extraConfigsReceived(config: DownloadJobExtraConfig) {
        // No extra configs required.
    }
}
