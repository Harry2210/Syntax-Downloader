package com.syntaxdownloader.downloader.downloaditem.ytdlp

import com.syntaxdownloader.downloader.utils.await
import com.syntaxdownloader.downloader.utils.speedlimiter.SpeedLimiter
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.async
import kotlinx.coroutines.awaitAll
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.delay
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.withContext
import okhttp3.OkHttpClient
import okhttp3.Request
import okio.Buffer
import okio.Source
import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.util.concurrent.atomic.AtomicLong

/**
 * Thrown when YouTube's signed stream URL has expired or is no longer
 * accepted. A new extraction produces a fresh URL, so callers should
 * re-extract instead of retrying the same URL.
 */
class StreamUrlExpiredException(message: String) : IOException(message)

/**
 * Downloads a direct media stream (for example a googlevideo.com URL) using
 * several parallel HTTP range connections.
 *
 * Each range is written to its own part file, so pausing, restarting the app
 * or resuming a download never loses already downloaded bytes. When every
 * range is complete the parts are concatenated into the target file.
 */
class YouTubeStreamDownloader(
    private val client: OkHttpClient,
    private val speedLimiters: List<SpeedLimiter> = emptyList(),
) {
    suspend fun download(
        url: String,
        headers: Map<String, String>,
        targetFile: File,
        expectedLength: Long?,
        connectionCount: Int,
        onProgress: (downloaded: Long) -> Unit,
    ): Long = withContext(Dispatchers.IO) {
        targetFile.parentFile?.mkdirs()
        val partsDir = File(targetFile.parentFile, "${targetFile.name}.parts")

        val totalLength = expectedLength?.takeIf { it > 0L }
            ?: probeLength(url, headers)

        if (totalLength == null || totalLength <= 0L) {
            return@withContext downloadBlind(url, headers, targetFile, onProgress)
        }

        if (targetFile.isFile && targetFile.length() == totalLength) {
            onProgress(totalLength)
            return@withContext totalLength
        }

        val count = connectionCount.coerceIn(1, MAX_CONNECTIONS)
        val ranges = splitRanges(totalLength, count)

        partsDir.mkdirs()
        val metadataFile = File(partsDir, "stream.info")
        val metadata = "$totalLength:$count"
        if (metadataFile.isFile && metadataFile.readText() != metadata) {
            // The stream changed (different format, length or connection count):
            // old parts are unusable.
            partsDir.deleteRecursively()
            partsDir.mkdirs()
        }
        metadataFile.writeText(metadata)

        val downloaded = AtomicLong(0L)
        ranges.forEachIndexed { index, range ->
            val existing = File(partsDir, "part-$index").length()
                .coerceAtMost(range.last - range.first + 1)
            downloaded.addAndGet(existing)
        }
        onProgress(downloaded.get())

        coroutineScope {
            ranges.mapIndexed { index, range ->
                async {
                    downloadRange(
                        url = url,
                        headers = headers,
                        partFile = File(partsDir, "part-$index"),
                        range = range,
                        totalLength = totalLength,
                        onBytes = { bytes ->
                            onProgress(downloaded.addAndGet(bytes))
                        },
                    )
                }
            }.awaitAll()
        }

        val assemblingFile = File(targetFile.parentFile, "${targetFile.name}.assembling")
        assemblingFile.outputStream().buffered().use { output ->
            for (index in ranges.indices) {
                val partFile = File(partsDir, "part-$index")
                val expected = ranges[index].last - ranges[index].first + 1
                if (partFile.length() < expected) {
                    error("Video stream part ${index + 1} is incomplete (${partFile.length()}/$expected bytes).")
                }
                partFile.inputStream().buffered().use { input ->
                    input.copyTo(output)
                }
            }
        }
        if (targetFile.exists() && !targetFile.delete()) {
            error("Can't replace the previous stream file: $targetFile")
        }
        if (!assemblingFile.renameTo(targetFile)) {
            assemblingFile.copyTo(targetFile, overwrite = true)
            assemblingFile.delete()
        }
        partsDir.deleteRecursively()
        onProgress(totalLength)
        totalLength
    }

    private suspend fun probeLength(url: String, headers: Map<String, String>): Long? {
        val request = Request.Builder()
            .url(url)
            .header("Range", "bytes=0-0")
            .header("Accept-Encoding", "identity")
            .apply { applyHeaders(headers) }
            .get()
            .build()
        client.newCall(request).await().use { response ->
            if (!response.isSuccessful && response.code != 416) {
                throw IOException("HTTP ${response.code} while probing the video stream.")
            }
            val contentRange = response.header("Content-Range")
            val total = contentRange?.substringAfterLast('/')?.toLongOrNull()
            if (total != null && total > 0L) {
                return total
            }
            return response.body?.contentLength()?.takeIf { it > 0L }
        }
    }

    private suspend fun downloadRange(
        url: String,
        headers: Map<String, String>,
        partFile: File,
        range: LongRange,
        totalLength: Long,
        onBytes: (Long) -> Unit,
    ) {
        val expectedPartLength = range.last - range.first + 1
        var attempt = 0
        while (true) {
            currentCoroutineContext().ensureActive()
            val already = partFile.length()
            if (already >= expectedPartLength) {
                return
            }
            val start = range.first + already
            val request = Request.Builder()
                .url(url)
                .header("Range", "bytes=$start-${range.last}")
                .header("Accept-Encoding", "identity")
                .apply { applyHeaders(headers) }
                .get()
                .build()
            val call = client.newCall(request)
            var failure: Exception? = null
            try {
                call.await().use { response ->
                    if (response.code == 416) {
                        if (partFile.length() >= expectedPartLength) return
                        throw IOException("The server rejected the resume range (HTTP 416).")
                    }
                    if (response.code == 403 || response.code == 410) {
                        throw StreamUrlExpiredException(
                            "The video stream URL expired (HTTP ${response.code})."
                        )
                    }
                    if (!response.isSuccessful) {
                        throw IOException("HTTP ${response.code} while downloading the video stream.")
                    }
                    val isFullRange = start == 0L && expectedPartLength == totalLength
                    if (response.code == 200 && !isFullRange) {
                        throw IOException("The server ignored the range request.")
                    }
                    val body = response.body ?: throw IOException("Empty response while downloading the video stream.")
                    val source = throttle(body.source())
                    FileOutputStream(partFile, true).buffered().use { output ->
                        val buffer = Buffer()
                        while (true) {
                            currentCoroutineContext().ensureActive()
                            val read = source.read(buffer, READ_BUFFER_SIZE)
                            if (read == -1L) break
                            output.write(buffer.readByteArray(read))
                            onBytes(read)
                        }
                    }
                }
                return
            } catch (e: CancellationException) {
                call.cancel()
                throw e
            } catch (e: StreamUrlExpiredException) {
                call.cancel()
                throw e
            } catch (e: Exception) {
                call.cancel()
                failure = e
            }
            attempt++
            if (attempt >= MAX_RETRIES) {
                throw failure ?: IOException("The video stream download failed.")
            }
            delay(1_000L * attempt)
        }
    }

    private suspend fun downloadBlind(
        url: String,
        headers: Map<String, String>,
        targetFile: File,
        onProgress: (downloaded: Long) -> Unit,
    ): Long {
        var attempt = 0
        while (true) {
            currentCoroutineContext().ensureActive()
            val request = Request.Builder()
                .url(url)
                .header("Accept-Encoding", "identity")
                .apply { applyHeaders(headers) }
                .get()
                .build()
            val call = client.newCall(request)
            var failure: Exception? = null
            try {
                call.await().use { response ->
                    if (!response.isSuccessful) {
                        throw IOException("HTTP ${response.code} while downloading the video stream.")
                    }
                    val body = response.body ?: throw IOException("Empty response while downloading the video stream.")
                    val source = throttle(body.source())
                    var written = 0L
                    FileOutputStream(targetFile, false).buffered().use { output ->
                        val buffer = Buffer()
                        while (true) {
                            currentCoroutineContext().ensureActive()
                            val read = source.read(buffer, READ_BUFFER_SIZE)
                            if (read == -1L) break
                            output.write(buffer.readByteArray(read))
                            written += read
                            onProgress(written)
                        }
                    }
                    return written
                }
            } catch (e: CancellationException) {
                call.cancel()
                throw e
            } catch (e: Exception) {
                call.cancel()
                failure = e
            }
            attempt++
            if (attempt >= MAX_RETRIES) {
                throw failure ?: IOException("The video stream download failed.")
            }
            delay(1_000L * attempt)
        }
    }

    private fun throttle(source: Source): Source {
        return speedLimiters.fold(source) { current, limiter -> limiter.source(current) }
    }

    private fun okhttp3.Request.Builder.applyHeaders(headers: Map<String, String>) {
        headers.forEach { (key, value) ->
            if (key.isBlank() || value.isBlank()) return@forEach
            if (key.equals("Host", ignoreCase = true)) return@forEach
            if (key.equals("Content-Length", ignoreCase = true)) return@forEach
            if (key.equals("Range", ignoreCase = true)) return@forEach
            header(key, value)
        }
    }

    private fun splitRanges(totalLength: Long, count: Int): List<LongRange> {
        val actualCount = count.coerceAtMost((totalLength / MIN_PART_SIZE).toInt().coerceAtLeast(1))
        val partSize = totalLength / actualCount
        return (0 until actualCount).map { index ->
            val from = index * partSize
            val to = if (index == actualCount - 1) totalLength - 1 else (index + 1) * partSize - 1
            from..to
        }
    }

    private companion object {
        const val MAX_CONNECTIONS = 8
        const val MAX_RETRIES = 4
        const val MIN_PART_SIZE = 256L * 1024L
        const val READ_BUFFER_SIZE = 64L * 1024L
    }
}
