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

    /**
     * Returns the YouTube video id of a watch, Shorts, live, embed or youtu.be
     * link, or null when the link is not a YouTube video page.
     */
    fun extractVideoId(link: String): String? {
        val url = runCatching { HttpUrlUtils.createURL(link) }.getOrNull() ?: return null
        val host = url.host.lowercase()
        if (!isYouTubeHost(host)) return null

        if (host == "youtu.be" || host.endsWith(".youtu.be")) {
            return url.pathSegments.firstOrNull { it.isNotBlank() }
        }

        val segments = url.pathSegments.filter { it.isNotBlank() }
        val candidate = when {
            segments.firstOrNull() == "watch" -> url.queryParameter("v")
            segments.size >= 2 && segments[0] in setOf("shorts", "live", "embed") -> segments[1]
            else -> null
        }
        return candidate?.takeIf { it.isNotBlank() }
    }

    /** A pure playlist page such as `youtube.com/playlist?list=...`. */
    fun isYouTubePlaylistUrl(link: String): Boolean {
        val url = runCatching { HttpUrlUtils.createURL(link) }.getOrNull() ?: return false
        if (!isYouTubeHost(url.host)) return false
        val segments = url.pathSegments.filter { it.isNotBlank() }
        return segments.firstOrNull() == "playlist" && !url.queryParameter("list").isNullOrBlank()
    }

    /** A channel page such as `/@name`, `/channel/UC...`, `/c/name`, `/user/name`. */
    fun isYouTubeChannelUrl(link: String): Boolean {
        val url = runCatching { HttpUrlUtils.createURL(link) }.getOrNull() ?: return false
        if (!isYouTubeHost(url.host)) return false
        if (url.host.lowercase().let { it == "youtu.be" || it.endsWith(".youtu.be") }) return false
        val segments = url.pathSegments.filter { it.isNotBlank() }
        val first = segments.firstOrNull() ?: return false
        if (first.startsWith("@")) return true
        return first in setOf("channel", "c", "user") && segments.size >= 2
    }

    /** True when the link points to a playlist or a channel. */
    fun isYouTubeCollectionUrl(link: String): Boolean {
        return isYouTubePlaylistUrl(link) || isYouTubeChannelUrl(link)
    }
}
