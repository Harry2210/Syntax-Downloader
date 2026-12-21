package com.syntaxdownloader.downloader.downloaditem.ytdlp

import com.syntaxdownloader.downloader.DownloadManager
import com.syntaxdownloader.downloader.destination.DownloadDestination
import com.syntaxdownloader.downloader.downloaditem.DownloadJob
import com.syntaxdownloader.downloader.downloaditem.DownloadJobExtraConfig
import com.syntaxdownloader.downloader.downloaditem.DownloadStatus
import com.syntaxdownloader.downloader.downloaditem.IDownloadItem
import com.syntaxdownloader.downloader.part.PartDownloadStatus
import com.syntaxdownloader.downloader.part.RangedPart
import com.syntaxdownloader.downloader.part.RangedParts
import com.syntaxdownloader.downloader.utils.speedlimiter.SpeedLimiter
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.cancel
import kotlinx.coroutines.currentCoroutineContext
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

    private val jobThrottler = SpeedLimiter()

    @Volatile
    private var lastSavedDownloadItem: YtDlpDownloadItem? = null

    @Volatile
    private var lastSavedParts: List<RangedPart> = emptyList()

    override fun getDestination(): DownloadDestination = destination

    override suspend fun actualBoot() {
        initializeDestination()
        loadPartState()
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
                var info = extractInfo()
                ensureActive()

                val part = ensurePrimaryPart()
                part.statusFlow.update { PartDownloadStatus.Connecting }

                downloadItem.status = DownloadStatus.Downloading
                if (downloadItem.startTime == null) {
                    downloadItem.startTime = System.currentTimeMillis()
                }
                info.durationSeconds?.let { downloadItem.duration = it }
                if (info.estimatedBytes > 0L) {
                    downloadItem.contentLength = info.estimatedBytes
                    part.to = info.estimatedBytes - 1L
                }
                saveState()
                onDownloadResumed()
                startAutoSaver()

                jobThrottler.bytesPerSecond(downloadItem.speedLimit)
                val streamDownloader = toolsManager.createStreamDownloader(
                    listOf(downloadManager.speedLimiter, jobThrottler)
                )

                var reExtracted = false
                var downloaded: DownloadedStreams
                while (true) {
                    try {
                        downloaded = downloadStreams(info, part, streamDownloader)
                        break
                    } catch (e: StreamUrlExpiredException) {
                        // Signed googlevideo URLs expire after a few hours.
                        // Extract fresh URLs and continue from the saved part
                        // files instead of failing the download.
                        if (reExtracted) throw e
                        reExtracted = true
                        info = extractInfo()
                    }
                }

                val finalFile = assembleOutput(downloaded.info, downloaded.files)
                destination.stagedOutputFile = finalFile
                val finalSize = finalFile.length()
                if (finalSize > 0L) {
                    downloadItem.contentLength = finalSize
                    part.from = 0L
                    part.to = finalSize - 1L
                    part.current = finalSize
                }
                part.statusFlow.update { PartDownloadStatus.Completed }
                onDownloadFinished()
            } catch (e: Exception) {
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

    private suspend fun extractInfo(): YouTubeVideoInfo {
        return toolsManager.extractVideo(
            link = downloadItem.link,
            maxHeight = downloadItem.videoQualityHeight,
            audioOnly = downloadItem.audioOnly,
            headers = downloadItem.headers,
        )
    }

    private data class DownloadedStreams(
        val info: YouTubeVideoInfo,
        val files: List<File>,
    )

    private suspend fun downloadStreams(
        info: YouTubeVideoInfo,
        part: RangedPart,
        streamDownloader: YouTubeStreamDownloader,
    ): DownloadedStreams {
        val streams = buildList {
            info.video?.let { add(it) }
            info.audio?.let { add(it) }
        }
        if (streams.isEmpty()) {
            error("No downloadable stream was found for this video.")
        }
        val files = streams.map { streamFile(destination.workDir, it) }

        var completedBytes = 0L
        streams.forEachIndexed { index, stream ->
            currentCoroutineContext().ensureActive()
            val downloaded = streamDownloader.download(
                url = stream.url,
                headers = mapOf("User-Agent" to stream.userAgent),
                targetFile = files[index],
                expectedLength = stream.contentLength,
                connectionCount = getConnectionCount(),
                onProgress = { bytes ->
                    part.current = completedBytes + bytes
                    part.statusFlow.update { PartDownloadStatus.ReceivingData }
                },
            )
            completedBytes += downloaded
            part.current = completedBytes
        }
        return DownloadedStreams(info, files)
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

    private fun getConnectionCount(): Int {
        return downloadItem.preferredConnectionCount
            ?: downloadManager.settings.defaultThreadCount
    }

    private fun streamFile(workDir: File, stream: YouTubeStream): File {
        val extension = when {
            stream.mimeType.startsWith("audio/mp4") -> "m4a"
            stream.mimeType.startsWith("audio/") -> "weba"
            stream.mimeType.startsWith("video/mp4") -> "mp4"
            else -> "webm"
        }
        // The itag is stable across re-extractions, so partial part files are
        // reused when an expired URL is refreshed.
        return File(workDir, "stream-${stream.itag}.$extension")
    }

    private suspend fun assembleOutput(
        info: YouTubeVideoInfo,
        streamFiles: List<File>,
    ): File {
        val outputExtension = destination.outputFile.extension.ifBlank { "mp4" }
        val mergedFile = File(destination.workDir, "output.$outputExtension")

        if (info.video == null) {
            // Audio-only download.
            val audioFile = streamFiles.first()
            if (audioFile.extension.equals(outputExtension, ignoreCase = true)) {
                return audioFile
            }
            toolsManager.muxStreams(audioFile, null, mergedFile)
            return mergedFile
        }

        val videoFile = streamFiles.first()
        if (info.audio != null) {
            toolsManager.muxStreams(videoFile, streamFiles[1], mergedFile)
            return mergedFile
        }
        if (videoFile.extension.equals(outputExtension, ignoreCase = true)) {
            return videoFile
        }
        toolsManager.muxStreams(videoFile, null, mergedFile)
        return mergedFile
    }

    override suspend fun pause(throwable: Throwable) {
        boot()
        activeDownloadScope?.cancel()
        activeDownloadScope = null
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
        jobThrottler.bytesPerSecond(downloadItem.speedLimit)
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
