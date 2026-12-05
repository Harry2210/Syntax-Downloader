package com.syntaxdownloader.desktop

import com.syntaxdownloader.util.nameWithoutExtension
import com.syntaxdownloader.util.readText
import com.syntaxdownloader.util.tryAtomicMove
import okio.FileSystem
import okio.Path
import okio.Path.Companion.toPath
import okio.sink
import java.io.File
import java.util.concurrent.ConcurrentHashMap


/**
 * Each embedded native binary has a corresponding SHA-256 signature file.
 */
object NativeExtractor {

    private lateinit var cacheDir: Path

    fun init(cacheDir: Path) {
        NativeExtractor.cacheDir = cacheDir
    }

    private val cache = ConcurrentHashMap<String, File>()

    fun getFromResource(path: String): File {
        return cache.computeIfAbsent(path) { resourcePath ->
            extractResource(resourcePath)
        }
    }

    private fun extractResource(resourcePath: String): File {
        val resource = resourcePath.toPath()
        val originalName = resource.name
        val nameWithoutExtension = resource.nameWithoutExtension

        val hash = getResourceHash(resourcePath)
        val targetDir = cacheDir.resolve(nameWithoutExtension).resolve(hash).toFile()
        // <cacheDir>/<nameWithoutExtension>/hash/<filename>
        val targetFile = targetDir.resolve(originalName)
        if (targetFile.isFile && targetFile.length() > 0) {
            targetFile.setExecutable(true, false)
            return targetFile
        }

        targetDir.mkdirs()

        val tempFile = File.createTempFile("tmp_${originalName}_", null, targetDir)

        try {
            FileSystem.RESOURCES.read(resource) {
                tempFile.sink().use { readAll(it) }
            }
            tempFile.tryAtomicMove(targetFile)
            targetFile.setExecutable(true, false)
            return targetFile
        } catch (e: Exception) {
            tempFile.delete()
            throw e
        }
    }

    private fun getResourceHash(resourcePath: String): String {
        val hashResource = "$resourcePath.sig".toPath()
        return hashResource.readText(FileSystem.RESOURCES).trim()
    }
}
