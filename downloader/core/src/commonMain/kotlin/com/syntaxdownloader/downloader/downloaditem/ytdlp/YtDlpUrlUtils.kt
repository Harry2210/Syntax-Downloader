package com.syntaxdownloader.downloader.downloaditem.ytdlp

import com.syntaxdownloader.util.HttpUrlUtils

object YtDlpUrlUtils {
    fun isYouTubeHost(host: String): Boolean {
        val value = host.lowercase()
        return value == "youtube.com" ||
            value.endsWith(".youtube.com") ||
            value == "youtu.be" ||
            value.endsWith(".youtu.be") ||
            value == "youtube-nocookie.com" ||
            value.endsWith(".youtube-nocookie.com")
    }

    fun isYouTubeVideoUrl(link: String): Boolean {
        val url = runCatching { HttpUrlUtils.createURL(link) }.getOrNull() ?: return false
        val host = url.host.lowercase()
        if (!isYouTubeHost(host)) return false

        if (host == "youtu.be" || host.endsWith(".youtu.be")) {
            return url.pathSegments.firstOrNull { it.isNotBlank() } != null
        }

        val path = url.encodedPath.lowercase()
        return when {
            path == "/watch" -> !url.queryParameter("v").isNullOrBlank()
            path.startsWith("/shorts/") -> path.removePrefix("/shorts/").substringBefore('/').isNotBlank()
            path.startsWith("/live/") -> path.removePrefix("/live/").substringBefore('/').isNotBlank()
            path.startsWith("/embed/") -> path.removePrefix("/embed/").substringBefore('/').isNotBlank()
            else -> false
        }
    }
}
