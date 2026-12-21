package com.syntaxdownloader.downloader.downloaditem.ytdlp

import com.syntaxdownloader.downloader.utils.speedlimiter.SpeedLimiter
import com.syntaxdownloader.util.tryAtomicMove
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.Json
import okhttp3.OkHttpClient
import okhttp3.Request
import java.io.File
import java.util.concurrent.TimeUnit
import java.util.zip.ZipInputStream

/**
 * Provides YouTube extraction and the small external tool set that is still
 * needed.
 *
 * Extraction and downloading are done natively inside the app
 * ([YouTubeExtractor] and [YouTubeStreamDownloader]); the only external binary
 * that may be required is FFmpeg, and only to merge a separate video and audio
 * stream into one file (a fast local remux with `-c copy`).
 */
class YtDlpToolsManager(
    private val toolsDir: File,
    okHttpClient: OkHttpClient,
    private val json: Json = Json { ignoreUnknownKeys = true },
    private val extraSearchDirs: List<File> = emptyList(),
) {
    private val client = okHttpClient

    private val downloadClient = okHttpClient.newBuilder()
        .connectTimeout(30, TimeUnit.SECONDS)
        .readTimeout(5, TimeUnit.MINUTES)
        .build()

    private val installLock = Mutex()

    private val isWindows = System.getProperty("os.name").orEmpty().lowercase().contains("win")

    private val ffmpegBinaryName = if (isWindows) "ffmpeg.exe" else "ffmpeg"
    private val ffprobeBinaryName = if (isWindows) "ffprobe.exe" else "ffprobe"

    private val extractor = YouTubeExtractor(
        okHttpClient = okHttpClient,
        json = json,
    )

    fun findFfmpeg(): File? = findExecutable(ffmpegBinaryName)

    fun createStreamDownloader(speedLimiters: List<SpeedLimiter>): YouTubeStreamDownloader {
        return YouTubeStreamDownloader(client, speedLimiters)
    }

    suspend fun extractVideo(
        link: String,
        maxHeight: Int? = null,
        audioOnly: Boolean = false,
        headers: Map<String, String>? = null,
    ): YouTubeVideoInfo {
        return extractor.extract(
            link = link,
            maxHeight = maxHeight,
            audioOnly = audioOnly,
            headers = headers,
        )
    }

    suspend fun expandLink(link: String): List<String> = withContext(Dispatchers.IO) {
        if (YtDlpUrlUtils.isYouTubeCollectionUrl(link)) {
            extractor.extractPlaylist(link)
        } else {
            listOf(link)
        }
    }

    suspend fun probeVideo(credentials: YtDlpDownloadCredentials): YtDlpResponseInfo = withContext(Dispatchers.IO) {
        val info = extractor.extract(
            link = credentials.link,
            headers = credentials.headers,
        )
        YtDlpResponseInfo(
            title = info.title,
            contentLength = info.estimatedBytes,
            duration = info.durationSeconds,
            webpageUrl = info.pageUrl,
        )
    }

    suspend fun ensureFfmpeg(): File? = withContext(Dispatchers.IO) {
        installLock.withLock {
            toolsDir.mkdirs()
            findFfmpeg() ?: if (isWindows) {
                downloadWindowsFfmpeg()
            } else {
                null
            }
        }
    }

    /**
     * Merges [videoFile] and [audioFile] into [outputFile] without re-encoding.
     * When [audioFile] is null the stream is only remuxed into the output
     * container.
     */
    suspend fun muxStreams(
        videoFile: File,
        audioFile: File?,
        outputFile: File,
    ) = withContext(Dispatchers.IO) {
        val ffmpeg = ensureFfmpeg()
            ?: error("FFmpeg is required to merge the video and audio streams.")
        outputFile.parentFile?.mkdirs()
        if (outputFile.exists()) {
            outputFile.delete()
        }
        val command = buildList {
            add(ffmpeg.absolutePath)
            add("-hide_banner")
            add("-loglevel")
            add("error")
            add("-y")
            add("-i")
            add(videoFile.absolutePath)
            if (audioFile != null) {
                add("-i")
                add(audioFile.absolutePath)
            }
            val isMp3 = outputFile.extension.equals("mp3", ignoreCase = true)
            if (isMp3) {
                add("-vn")
                add("-c:a")
                add("libmp3lame")
                add("-q:a")
                add("2")
            } else {
                add("-c")
                add("copy")
                if (outputFile.extension.equals("mp4", ignoreCase = true) ||
                    outputFile.extension.equals("m4a", ignoreCase = true) ||
                    outputFile.extension.equals("mov", ignoreCase = true)
                ) {
                    add("-movflags")
                    add("+faststart")
                }
            }
            add(outputFile.absolutePath)
        }
        val process = ProcessBuilder(command)
            .redirectErrorStream(true)
            .start()
        val outputText = StringBuilder()
        val readerThread = Thread {
            process.inputStream.bufferedReader().useLines { lines ->
                lines.forEach { line ->
                    synchronized(outputText) {
                        if (outputText.length < 8_000) {
                            outputText.appendLine(line)
                        }
                    }
                }
            }
        }.apply {
            isDaemon = true
            start()
        }
        try {
            val finished = waitForProcessCancellable(process, timeoutSeconds = 10 * 60)
            readerThread.join(2_000)
            if (!finished) {
                process.destroyForcibly()
                error("Timed out while merging the video and audio streams.")
            }
            val exitCode = process.exitValue()
            if (exitCode != 0 || !outputFile.isFile || outputFile.length() <= 0L) {
                val details = synchronized(outputText) { outputText.toString().trim() }
                error(
                    "FFmpeg could not merge the streams (exit code $exitCode)." +
                        if (details.isNotBlank()) " $details" else ""
                )
            }
        } catch (e: CancellationException) {
            process.destroyForcibly()
            throw e
        }
    }

    private suspend fun waitForProcessCancellable(process: Process, timeoutSeconds: Long): Boolean {
        val deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(timeoutSeconds)
        while (process.isAlive) {
            currentCoroutineContext().ensureActive()
            if (System.nanoTime() >= deadline) {
                return false
            }
            process.waitFor(200, TimeUnit.MILLISECONDS)
        }
        return true
    }

    private fun findExecutable(binaryName: String): File? {
        val candidates = buildList {
            add(File(toolsDir, binaryName))
            extraSearchDirs.forEach { dir ->
                add(File(dir, binaryName))
                add(File(dir, "tools/$binaryName"))
            }
            System.getenv("PATH")
                ?.split(File.pathSeparator)
                ?.filter { it.isNotBlank() }
                ?.forEach { dir -> add(File(dir, binaryName)) }
            if (isWindows) {
                System.getenv("LOCALAPPDATA")?.takeIf { it.isNotBlank() }?.let { localAppData ->
                    add(File(localAppData, "Microsoft/WinGet/Links/$binaryName"))
                }
            }
        }
        return candidates.firstOrNull { it.isFile && (isWindows || it.canExecute()) }
    }

    private suspend fun downloadWindowsFfmpeg(): File? {
        val zipFile = File(toolsDir, "ffmpeg-win64.zip.tmp")
        return try {
            downloadFile(FFMPEG_WINDOWS_ZIP_URL, zipFile)
            var extractedFfmpeg: File? = null
            ZipInputStream(zipFile.inputStream().buffered()).use { zip ->
                while (true) {
                    currentCoroutineContext().ensureActive()
                    val entry = zip.nextEntry ?: break
                    if (!entry.isDirectory) {
                        val fileName = entry.name.substringAfterLast('/')
                        if (fileName.equals(ffmpegBinaryName, ignoreCase = true) ||
                            fileName.equals(ffprobeBinaryName, ignoreCase = true)
                        ) {
                            val outFile = File(toolsDir, fileName)
                            val tempOut = File(toolsDir, "$fileName.tmp")
                            tempOut.outputStream().buffered().use { output ->
                                zip.copyTo(output)
                            }
                            tempOut.tryAtomicMove(outFile)
                            if (fileName.equals(ffmpegBinaryName, ignoreCase = true)) {
                                extractedFfmpeg = outFile
                            }
                        }
                    }
                    zip.closeEntry()
                }
            }
            extractedFfmpeg ?: error("Downloaded FFmpeg archive did not contain $ffmpegBinaryName.")
        } finally {
            zipFile.delete()
        }
    }

    private suspend fun downloadFile(url: String, destination: File) {
        currentCoroutineContext().ensureActive()
        destination.parentFile?.mkdirs()
        val request = Request.Builder().url(url).get().build()
        val call = downloadClient.newCall(request)
        try {
            call.execute().use { response ->
                if (!response.isSuccessful) {
                    error("Failed to download $url (HTTP ${response.code}).")
                }
                val body = response.body ?: error("Empty response while downloading $url.")
                body.byteStream().buffered().use { input ->
                    destination.outputStream().buffered().use { output ->
                        val buffer = ByteArray(16 * 1024)
                        while (true) {
                            currentCoroutineContext().ensureActive()
                            val read = input.read(buffer)
                            if (read == -1) break
                            output.write(buffer, 0, read)
                        }
                    }
                }
            }
        } catch (e: CancellationException) {
            call.cancel()
            destination.delete()
            throw e
        } catch (e: Exception) {
            destination.delete()
            throw e
        }
    }

    private companion object {
        const val FFMPEG_WINDOWS_ZIP_URL =
            "https://github.com/yt-dlp/FFmpeg-Builds/releases/latest/download/ffmpeg-master-latest-win64-gpl.zip"
    }
}
