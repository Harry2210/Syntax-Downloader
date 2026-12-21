package com.syntaxdownloader.downloader.downloaditem.ytdlp

import com.syntaxdownloader.downloader.destination.DestWriter
import com.syntaxdownloader.downloader.destination.DownloadDestination
import com.syntaxdownloader.downloader.part.DownloadPart
import com.syntaxdownloader.util.tryAtomicMove
import java.io.File

class YtDlpDestination(
    outputFile: File,
    val workDir: File,
) : DownloadDestination(outputFile = outputFile) {

    @Volatile
    var stagedOutputFile: File? = null

    fun findCompletedFile(): File? {
        stagedOutputFile?.takeIf { it.isFile }?.let { return it }
        if (!workDir.isDirectory) return null
        val files = workDir.listFiles().orEmpty()
            .filter { file ->
                file.isFile &&
                    file.name.startsWith("output.") &&
                    !file.name.endsWith(".part", ignoreCase = true) &&
                    !file.name.endsWith(".ytdl", ignoreCase = true) &&
                    !file.name.endsWith(".temp", ignoreCase = true) &&
                    !file.name.endsWith(".assembling", ignoreCase = true)
            }
        // The merged output is named exactly "output.<container>"; formats
        // downloaded by the old yt-dlp flow look like "output.f137.mp4" and
        // must not be mistaken for the finished video.
        val exactOutput = files
            .filter { file -> file.name.substringAfter("output.").count { it == '.' } == 0 }
            .maxByOrNull { it.length() }
        return (exactOutput ?: files.maxByOrNull { it.length() })?.also {
            stagedOutputFile = it
        }
    }

    override fun getWriterFor(part: DownloadPart): DestWriter {
        error("YtDlpDestination does not expose random-access writers.")
    }

    override fun canGetFileWriter(): Boolean = false

    override suspend fun prepareFile(onProgressUpdate: (Int?) -> Unit) {
        prepareDestinationFolder(outputFile)
        workDir.mkdirs()
        if (!workDir.isDirectory) {
            error("Cannot create working directory for video download: $workDir")
        }
    }

    override suspend fun isDownloadedPartsIsValid(): Boolean {
        return findCompletedFile()?.exists() == true
    }

    override fun flush() {
        // Streams are written directly to files inside workDir.
    }

    override fun onAllPartsCompleted(onProgressUpdate: (Int?) -> Unit) {
        val staged = findCompletedFile()
        if (staged != null && staged.exists()) {
            prepareDestinationFolder(outputFile)
            if (outputFile.exists()) {
                outputFile.delete()
            }
            try {
                staged.tryAtomicMove(outputFile)
            } catch (e: Exception) {
                throw IllegalStateException(
                    "Failed to move downloaded video to output file: ${e.localizedMessage}",
                    e,
                )
            }
        }
        super.onAllPartsCompleted(onProgressUpdate)
    }

    override fun cleanUpJunkFiles() {
        stagedOutputFile = null
        workDir.deleteRecursively()
    }
}
