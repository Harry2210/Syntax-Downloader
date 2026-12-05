package com.syntaxdownloader.downloader.downloaditem.ytdlp

import com.syntaxdownloader.downloader.downloaditem.IDownloadItem
import com.syntaxdownloader.util.tryAtomicMove
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withContext
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.doubleOrNull
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.longOrNull
import okhttp3.OkHttpClient
import okhttp3.Request
import java.io.File
import java.util.concurrent.TimeUnit
import java.util.zip.ZipInputStream

class YtDlpToolsManager(
    private val toolsDir: File,
    okHttpClient: OkHttpClient,
    private val json: Json = Json { ignoreUnknownKeys = true },
    private val extraSearchDirs: List<File> = emptyList(),
) {
    private val downloadClient = okHttpClient.newBuilder()
        .connectTimeout(30, TimeUnit.SECONDS)
        .readTimeout(5, TimeUnit.MINUTES)
        .build()

    private val installLock = Mutex()

    private val isWindows = System.getProperty("os.name").orEmpty().lowercase().contains("win")
    private val isMac = System.getProperty("os.name").orEmpty().lowercase().let {
        it.contains("mac") || it.contains("darwin")
    }

    private val ytDlpBinaryName = if (isWindows) "yt-dlp.exe" else "yt-dlp"
    private val ffmpegBinaryName = if (isWindows) "ffmpeg.exe" else "ffmpeg"
    private val ffprobeBinaryName = if (isWindows) "ffprobe.exe" else "ffprobe"

    fun findYtDlp(): File? = findExecutable(ytDlpBinaryName)

    fun findFfmpeg(): File? = findExecutable(ffmpegBinaryName)

    suspend fun ensureTools(requireFfmpeg: Boolean = true): ResolvedYtDlpTools = withContext(Dispatchers.IO) {
        installLock.withLock {
            toolsDir.mkdirs()
            val ytDlp = findYtDlp() ?: downloadYtDlp()
            val ffmpeg = findFfmpeg() ?: if (requireFfmpeg && isWindows) {
                downloadWindowsFfmpeg()
            } else {
                null
            }
            ResolvedYtDlpTools(
                ytDlpExecutable = ytDlp,
                ffmpegDirectory = ffmpeg?.parentFile,
            )
        }
    }

    suspend fun probeVideo(credentials: YtDlpDownloadCredentials): YtDlpResponseInfo = withContext(Dispatchers.IO) {
        val tools = ensureTools(requireFfmpeg = false)
        val command = buildList {
            add(tools.ytDlpExecutable.absolutePath)
            add("--no-playlist")
            add("--dump-single-json")
            add("--no-warnings")
            addHeaderArgs(credentials, this)
            add("--")
            add(credentials.link)
        }

        val process = ProcessBuilder(command)
            .redirectErrorStream(false)
            .start()

        var stdoutText = ""
        var stderrText = ""
        val outThread = Thread {
            stdoutText = process.inputStream.bufferedReader().readText()
        }.apply { isDaemon = true; start() }
        val errThread = Thread {
            stderrText = process.errorStream.bufferedReader().readText()
        }.apply { isDaemon = true; start() }

        try {
            val finished = waitForProcessCancellable(process, timeoutSeconds = 45)
            outThread.join(2_000)
            errThread.join(2_000)
            if (!finished) {
                process.destroyForcibly()
                error("Timed out while reading video info with yt-dlp.")
            }
            val exitCode = process.exitValue()
            if (exitCode != 0) {
                val errorMessage = extractYtDlpError(stderrText)
                    ?: "yt-dlp exited with code $exitCode."
                error(errorMessage)
            }
            parseProbeJson(stdoutText, credentials.link)
        } catch (e: CancellationException) {
            process.destroyForcibly()
            throw e
        }
    }

    fun buildDownloadCommand(
        tools: ResolvedYtDlpTools,
        credentials: YtDlpDownloadCredentials,
        outputTemplate: File,
        speedLimitBytesPerSec: Long,
    ): List<String> {
        return buildList {
            add(tools.ytDlpExecutable.absolutePath)
            add("--no-playlist")
            add("--newline")
            add("--continue")
            tools.ffmpegDirectory?.let { dir ->
                add("--ffmpeg-location")
                add(dir.absolutePath)
            }
            add("-f")
            add("bv*[ext=mp4]+ba[ext=m4a]/b[ext=mp4]/bv*+ba/b")
            add("--merge-output-format")
            add("mp4")
            if (speedLimitBytesPerSec > 0L) {
                add("--limit-rate")
                add(speedLimitBytesPerSec.toString())
            }
            add("--progress-template")
            add("download:$PROGRESS_PREFIX%(progress.downloaded_bytes)s|%(progress.total_bytes)s|%(progress.total_bytes_estimate)s|%(progress.speed)s|%(progress.status)s")
            addHeaderArgs(credentials, this)
            add("-o")
            add(outputTemplate.absolutePath)
            add("--")
            add(credentials.link)
        }
    }

    private fun addHeaderArgs(credentials: YtDlpDownloadCredentials, args: MutableList<String>) {
        credentials.userAgent?.takeIf { it.isNotBlank() }?.let { ua ->
            args.add("--user-agent")
            args.add(ua)
        }
        credentials.headers?.forEach { (key, value) ->
            if (!key.equals("Host", ignoreCase = true) && !key.equals("Content-Length", ignoreCase = true)) {
                args.add("--add-header")
                args.add("$key: $value")
            }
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

    private fun parseProbeJson(rawJson: String, fallbackUrl: String): YtDlpResponseInfo {
        val jsonLine = rawJson.lineSequence()
            .map { it.trim() }
            .lastOrNull { it.startsWith("{") && it.endsWith("}") }
            ?: error("yt-dlp did not return video metadata.")

        val obj = json.parseToJsonElement(jsonLine).jsonObject
        val title = obj["title"]?.jsonPrimitive?.content?.takeIf { it.isNotBlank() }
        val duration = obj["duration"]?.jsonPrimitive?.doubleOrNull
        val webpageUrl = obj["webpage_url"]?.jsonPrimitive?.content?.takeIf { it.isNotBlank() } ?: fallbackUrl
        val contentLength = extractEstimatedSize(obj)
        return YtDlpResponseInfo(
            title = title,
            contentLength = contentLength,
            duration = duration,
            webpageUrl = webpageUrl,
        )
    }

    private fun extractEstimatedSize(obj: JsonObject): Long {
        val direct = obj["filesize"]?.jsonPrimitive?.longOrNull
            ?: obj["filesize_approx"]?.jsonPrimitive?.longOrNull
        if (direct != null && direct > 0L) {
            return direct
        }
        val requested = obj["requested_formats"]?.jsonArray
        if (requested != null && requested.isNotEmpty()) {
            var sum = 0L
            for (element in requested) {
                val formatObj = element.jsonObject
                val partSize = formatObj["filesize"]?.jsonPrimitive?.longOrNull
                    ?: formatObj["filesize_approx"]?.jsonPrimitive?.longOrNull
                    ?: 0L
                if (partSize <= 0L) {
                    return IDownloadItem.LENGTH_UNKNOWN
                }
                sum += partSize
            }
            if (sum > 0L) return sum
        }
        return IDownloadItem.LENGTH_UNKNOWN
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

    private suspend fun downloadYtDlp(): File {
        val url = when {
            isWindows -> YTDLP_WINDOWS_URL
            isMac -> YTDLP_MACOS_URL
            else -> YTDLP_LINUX_URL
        }
        val target = File(toolsDir, ytDlpBinaryName)
        val temp = File(toolsDir, "$ytDlpBinaryName.tmp")
        downloadFile(url, temp)
        temp.tryAtomicMove(target)
        if (!isWindows) {
            target.setExecutable(true)
        }
        return target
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

    companion object {
        const val PROGRESS_PREFIX = "SDM_PROGRESS|"
        private const val YTDLP_WINDOWS_URL =
            "https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp.exe"
        private const val YTDLP_MACOS_URL =
            "https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp_macos"
        private const val YTDLP_LINUX_URL =
            "https://github.com/yt-dlp/yt-dlp/releases/latest/download/yt-dlp"
        private const val FFMPEG_WINDOWS_ZIP_URL =
            "https://github.com/yt-dlp/FFmpeg-Builds/releases/latest/download/ffmpeg-master-latest-win64-gpl.zip"

        fun extractYtDlpError(stderr: String): String? {
            return stderr.lineSequence()
                .map { it.trim() }
                .filter { it.isNotEmpty() }
                .lastOrNull { it.startsWith("ERROR:", ignoreCase = true) }
                ?: stderr.lineSequence()
                    .map { it.trim() }
                    .lastOrNull { it.isNotEmpty() }
        }
    }
}

data class ResolvedYtDlpTools(
    val ytDlpExecutable: File,
    val ffmpegDirectory: File?,
)
