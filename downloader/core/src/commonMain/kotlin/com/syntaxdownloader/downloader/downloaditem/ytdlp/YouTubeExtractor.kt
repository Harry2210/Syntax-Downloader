package com.syntaxdownloader.downloader.downloaditem.ytdlp

import com.syntaxdownloader.downloader.utils.await
import com.syntaxdownloader.util.HttpUrlUtils
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.ensureActive
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonElement
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.contentOrNull
import kotlinx.serialization.json.intOrNull
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import kotlinx.serialization.json.longOrNull
import kotlinx.serialization.json.put
import kotlinx.serialization.json.putJsonObject
import okhttp3.MediaType.Companion.toMediaType
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.RequestBody.Companion.toRequestBody
import java.io.File
import java.io.IOException
import java.util.concurrent.TimeUnit

/**
 * A single downloadable media stream of a YouTube video.
 *
 * The URL is a direct googlevideo.com link, so it can be downloaded with the
 * normal HTTP engine instead of shelling out to an external downloader.
 */
data class YouTubeStream(
    val itag: Int,
    val url: String,
    val mimeType: String,
    val contentLength: Long?,
    val isAudioOnly: Boolean,
    val isVideoOnly: Boolean,
    val qualityLabel: String?,
    val bitrate: Long?,
    val height: Int?,
    val codecs: String,
    val userAgent: String,
)

/**
 * Result of a native YouTube extraction.
 *
 * [video] is either a muxed stream (video + audio in one file) or a video-only
 * stream. When [audio] is not null and [video] is not null the two streams must
 * be merged afterwards. For an audio-only download [video] is null.
 */
data class YouTubeVideoInfo(
    val videoId: String,
    val title: String?,
    val author: String?,
    val durationSeconds: Double?,
    val isLive: Boolean,
    val video: YouTubeStream?,
    val audio: YouTubeStream?,
    val estimatedBytes: Long,
) {
    val needsMux: Boolean get() = audio != null && video != null
    val pageUrl: String get() = "https://www.youtube.com/watch?v=$videoId"
}

/**
 * Extracts playable YouTube streams using YouTube's own InnerTube player API.
 *
 * This replaces the external yt-dlp process: a single HTTPS request returns the
 * stream URLs, title and duration, which makes probing and starting a download
 * almost instant. Several official client contexts are tried because YouTube
 * regularly restricts one of them; the first client that returns direct URLs
 * wins.
 *
 * Only URLs that YouTube returns directly are used. Formats protected by a
 * signature cipher are skipped, and the next client is tried instead.
 */
class YouTubeExtractor(
    okHttpClient: OkHttpClient,
    private val json: Json = Json { ignoreUnknownKeys = true },
) {
    private val client = okHttpClient.newBuilder()
        .connectTimeout(20, TimeUnit.SECONDS)
        .readTimeout(30, TimeUnit.SECONDS)
        .build()

    /**
     * Extracts the best stream for the given preferences.
     *
     * @param maxHeight maximum video height, null means the default cap (1080p).
     * @param audioOnly when true only the best audio stream is returned.
     * @param headers optional request headers; a "Cookie" value is forwarded to
     * YouTube (either a raw cookie header or a path to a Netscape cookies.txt).
     */
    suspend fun extract(
        link: String,
        maxHeight: Int? = null,
        audioOnly: Boolean = false,
        headers: Map<String, String>? = null,
    ): YouTubeVideoInfo {
        val videoId = YtDlpUrlUtils.extractVideoId(link)
            ?: error("This link is not a supported YouTube video URL.")
        val cookie = resolveCookies(headers)
        val problems = mutableListOf<String>()
        for (profile in clientProfiles) {
            currentCoroutineContext().ensureActive()
            var info: YouTubeVideoInfo? = null
            var reason: String? = null
            try {
                info = requestVideoInfo(
                    videoId = videoId,
                    profile = profile,
                    maxHeight = maxHeight ?: MAX_VIDEO_HEIGHT,
                    audioOnly = audioOnly,
                    cookie = cookie,
                )
            } catch (e: CancellationException) {
                throw e
            } catch (e: Exception) {
                reason = e.message
            }
            if (info != null) {
                return info
            }
            if (!reason.isNullOrBlank()) {
                problems.add("${profile.name}: $reason")
            }
        }
        error(
            "YouTube did not return a downloadable stream. " +
                problems.joinToString(" | ").take(400)
        )
    }

    /**
     * Expands a playlist or channel link into individual video links.
     *
     * Playlist pages (`/playlist?list=...`) and channel pages (`/@name`,
     * `/channel/...`, `/c/...`, `/user/...`) are supported. A watch link that
     * happens to contain a `list` parameter is treated as a single video.
     */
    suspend fun extractPlaylist(link: String, limit: Int = MAX_PLAYLIST_ENTRIES): List<String> {
        val url = runCatching { HttpUrlUtils.createURL(link) }.getOrNull()
            ?: error("This link is not a valid URL.")
        if (!YtDlpUrlUtils.isYouTubeHost(url.host)) {
            error("This link is not a YouTube playlist or channel URL.")
        }
        val segments = url.pathSegments.filter { it.isNotBlank() }
        val ids = linkedSetOf<String>()
        val playlistId = url.queryParameter("list")
        if (segments.firstOrNull() == "playlist" && !playlistId.isNullOrBlank()) {
            collectBrowseEntries(
                browseId = "VL$playlistId",
                params = null,
                limit = limit,
                ids = ids,
            )
        } else {
            val cleanUrl = url.toString().substringBefore('?').substringBefore('#').trimEnd('/')
            val channelUrl = if (cleanUrl.endsWith("/videos")) cleanUrl else "$cleanUrl/videos"
            val browseId = resolveChannelBrowseId(channelUrl)
                ?: error("Could not resolve this YouTube channel.")
            collectBrowseEntries(
                browseId = browseId,
                params = CHANNEL_VIDEOS_TAB_PARAMS,
                limit = limit,
                ids = ids,
            )
        }
        return ids.map { "https://www.youtube.com/watch?v=$it" }
    }

    private suspend fun requestVideoInfo(
        videoId: String,
        profile: ClientProfile,
        maxHeight: Int,
        audioOnly: Boolean,
        cookie: String?,
    ): YouTubeVideoInfo? {
        val body = buildJsonObject {
            putJsonObject("context") {
                putJsonObject("client") {
                    putClientFields(profile)
                }
            }
            put("videoId", videoId)
            put("contentCheckOk", true)
            put("racyCheckOk", true)
        }

        val responseJson = postInnerTube("player", body, profile, cookie)
        val playability = responseJson["playabilityStatus"]?.jsonObject
        val status = playability?.get("status")?.jsonPrimitive?.contentOrNull
        if (status != "OK") {
            val reason = playability?.get("reason")?.jsonPrimitive?.contentOrNull
            throw IOException(reason ?: "playability status is ${status ?: "unknown"}.")
        }

        val details = responseJson["videoDetails"]?.jsonObject
        val isLive = details?.get("isLive")?.jsonPrimitive?.contentOrNull?.toBooleanStrictOrNull() == true ||
            details?.get("isLiveContent")?.jsonPrimitive?.contentOrNull?.toBooleanStrictOrNull() == true
        val streamingData = responseJson["streamingData"]?.jsonObject
            ?: throw IOException("YouTube returned no streaming data.")

        val muxed = streamingData["formats"]?.jsonArray.orEmpty()
            .mapNotNull { parseStream(it.jsonObject, profile.userAgent) }
        val adaptive = streamingData["adaptiveFormats"]?.jsonArray.orEmpty()
            .mapNotNull { parseStream(it.jsonObject, profile.userAgent) }

        if (isLive) {
            throw IOException("Live streams are not supported by the fast extractor yet.")
        }

        val selection = selectStreams(muxed, adaptive, maxHeight, audioOnly)
            ?: throw IOException("No directly downloadable stream was returned.")

        val title = details?.get("title")?.jsonPrimitive?.contentOrNull
        val author = details?.get("author")?.jsonPrimitive?.contentOrNull
        val duration = details?.get("lengthSeconds")?.jsonPrimitive?.contentOrNull
            ?.toDoubleOrNull()

        val selectedStreams = listOfNotNull(selection.first, selection.second)
        val estimatedBytes = if (selectedStreams.all { (it.contentLength ?: 0L) > 0L }) {
            selectedStreams.sumOf { it.contentLength ?: 0L }
        } else {
            -1L
        }

        return YouTubeVideoInfo(
            videoId = videoId,
            title = title,
            author = author,
            durationSeconds = duration,
            isLive = isLive,
            video = selection.first,
            audio = selection.second,
            estimatedBytes = estimatedBytes,
        )
    }

    private fun parseStream(obj: JsonObject, userAgent: String): YouTubeStream? {
        // Formats with signatureCipher need JS deciphering; the chosen client
        // contexts normally return plain URLs, so skip the ciphered ones.
        val url = obj["url"]?.jsonPrimitive?.contentOrNull?.takeIf { it.isNotBlank() } ?: return null
        val mimeType = obj["mimeType"]?.jsonPrimitive?.contentOrNull.orEmpty()
        val codecs = mimeType.substringAfter("codecs=", "").trim().trim('"')
        val audioQuality = obj["audioQuality"]?.jsonPrimitive?.contentOrNull
        val hasVideo = mimeType.startsWith("video/")
        val hasAudio = mimeType.startsWith("audio/") ||
            audioQuality != null ||
            codecs.contains("mp4a") ||
            codecs.contains("opus")
        if (!hasVideo && !hasAudio) return null
        return YouTubeStream(
            itag = obj["itag"]?.jsonPrimitive?.intOrNull ?: 0,
            url = url,
            mimeType = mimeType,
            contentLength = obj["contentLength"]?.jsonPrimitive?.contentOrNull?.toLongOrNull()
                ?: obj["contentLength"]?.jsonPrimitive?.longOrNull,
            isAudioOnly = hasAudio && !hasVideo,
            isVideoOnly = hasVideo && !hasAudio,
            qualityLabel = obj["qualityLabel"]?.jsonPrimitive?.contentOrNull,
            bitrate = obj["bitrate"]?.jsonPrimitive?.longOrNull,
            height = obj["height"]?.jsonPrimitive?.intOrNull,
            codecs = codecs,
            userAgent = userAgent,
        )
    }

    private fun selectStreams(
        muxed: List<YouTubeStream>,
        adaptive: List<YouTubeStream>,
        maxHeight: Int,
        audioOnly: Boolean,
    ): Pair<YouTubeStream?, YouTubeStream?>? {
        val videoOnly = adaptive.filter { it.isVideoOnly }
        val audioOnlyStreams = adaptive.filter { it.isAudioOnly }
        val muxedOnly = muxed.filter { !it.isVideoOnly && !it.isAudioOnly }

        val bestAudio = audioOnlyStreams.sortedWith(audioComparator()).firstOrNull()
        if (audioOnly) {
            return if (bestAudio != null) null to bestAudio else null
        }

        val bestVideo = videoOnly
            .filter { (it.height ?: 0) in 1..maxHeight }
            .sortedWith(videoComparator())
            .firstOrNull()
            ?: videoOnly
                .filter { it.height != null }
                .minByOrNull { it.height ?: Int.MAX_VALUE }

        val bestMuxed = muxedOnly
            .sortedWith(videoComparator())
            .firstOrNull()

        if (bestVideo != null && bestAudio != null) {
            return bestVideo to bestAudio
        }
        if (bestMuxed != null) {
            return bestMuxed to null
        }
        if (bestVideo != null) {
            return bestVideo to null
        }
        return null
    }

    private fun videoComparator(): Comparator<YouTubeStream> {
        return compareByDescending<YouTubeStream> { it.mimeType.startsWith("video/mp4") }
            .thenByDescending { it.codecs.contains("avc1") }
            .thenByDescending { it.height ?: 0 }
            .thenByDescending { it.bitrate ?: 0L }
    }

    private fun audioComparator(): Comparator<YouTubeStream> {
        return compareByDescending<YouTubeStream> { it.mimeType.startsWith("audio/mp4") }
            .thenByDescending { it.bitrate ?: 0L }
    }

    // ---------------------------------------------------------------------
    // Playlist / channel expansion
    // ---------------------------------------------------------------------

    private suspend fun resolveChannelBrowseId(channelUrl: String): String? {
        val body = buildJsonObject {
            putJsonObject("context") {
                putJsonObject("client") {
                    putClientFields(browseProfile)
                }
            }
            put("url", channelUrl)
        }
        val response = postInnerTube("navigation/resolve_url", body, browseProfile, cookie = null)
        return findFirstString(response) { key, value ->
            key == "browseId" && value.startsWith("UC")
        }
    }

    private suspend fun collectBrowseEntries(
        browseId: String?,
        params: String?,
        limit: Int,
        ids: MutableSet<String>,
    ) {
        var continuation: String? = null
        repeat(MAX_PLAYLIST_PAGES) {
            currentCoroutineContext().ensureActive()
            val body = buildJsonObject {
                putJsonObject("context") {
                    putJsonObject("client") {
                        putClientFields(browseProfile)
                    }
                }
                if (continuation != null) {
                    put("continuation", continuation)
                } else {
                    if (browseId != null) put("browseId", browseId)
                    if (params != null) put("params", params)
                }
            }
            val response = postInnerTube("browse", body, browseProfile, cookie = null)
            val videoIds = mutableListOf<String>()
            val tokens = mutableListOf<String>()
            walkBrowseResponse(response, videoIds, tokens)
            videoIds.forEach { id ->
                if (ids.size < limit) ids.add(id)
            }
            if (ids.size >= limit) return
            continuation = tokens.lastOrNull() ?: return
        }
    }

    private fun walkBrowseResponse(
        element: JsonElement,
        videoIds: MutableList<String>,
        tokens: MutableList<String>,
    ) {
        fun addVideoId(id: String?) {
            if (!id.isNullOrBlank() && id !in videoIds) videoIds.add(id)
        }

        when (element) {
            is JsonObject -> {
                // Classic renderers.
                element["playlistVideoRenderer"]?.asObjectOrNull()?.let { renderer ->
                    addVideoId(renderer["videoId"]?.asStringOrNull())
                }
                element["videoRenderer"]?.asObjectOrNull()?.let { renderer ->
                    addVideoId(renderer["videoId"]?.asStringOrNull())
                }
                element["gridVideoRenderer"]?.asObjectOrNull()?.let { renderer ->
                    addVideoId(renderer["videoId"]?.asStringOrNull())
                }
                // Newer renderer used by channel and playlist pages.
                element["lockupViewModel"]?.asObjectOrNull()?.let { lockup ->
                    val contentType = lockup["contentType"]?.asStringOrNull()
                    if (contentType == null || contentType.contains("VIDEO") || contentType.contains("SHORTS")) {
                        addVideoId(lockup["contentId"]?.asStringOrNull())
                    }
                }
                // Shorts shelf.
                element["reelWatchEndpoint"]?.asObjectOrNull()?.let { reel ->
                    addVideoId(reel["videoId"]?.asStringOrNull())
                }
                // Pagination tokens only from real continuation items, not
                // from menu commands.
                element["continuationItemRenderer"]?.asObjectOrNull()?.let { item ->
                    val token = item["continuationEndpoint"]?.asObjectOrNull()
                        ?.get("continuationCommand")?.asObjectOrNull()
                        ?.get("token")?.asStringOrNull()
                    if (token != null && token !in tokens) tokens.add(token)
                }
                element.forEach { (_, value) -> walkBrowseResponse(value, videoIds, tokens) }
            }

            is JsonArray -> element.forEach { walkBrowseResponse(it, videoIds, tokens) }
            else -> Unit
        }
    }

    private fun findFirstString(
        element: JsonElement,
        predicate: (key: String, value: String) -> Boolean,
    ): String? {
        return when (element) {
            is JsonObject -> {
                for ((key, value) in element) {
                    val string = (value as? JsonPrimitive)?.contentOrNull
                    if (string != null && predicate(key, string)) return string
                    findFirstString(value, predicate)?.let { return it }
                }
                null
            }

            is JsonArray -> {
                for (item in element) {
                    findFirstString(item, predicate)?.let { return it }
                }
                null
            }

            else -> null
        }
    }

    private fun JsonElement.asObjectOrNull(): JsonObject? = this as? JsonObject

    private fun JsonElement.asStringOrNull(): String? {
        val primitive = this as? JsonPrimitive ?: return null
        return if (primitive.isString) primitive.content else null
    }

    // ---------------------------------------------------------------------
    // HTTP
    // ---------------------------------------------------------------------

    private suspend fun postInnerTube(
        path: String,
        body: JsonObject,
        profile: ClientProfile,
        cookie: String?,
    ): JsonObject {
        val requestBuilder = Request.Builder()
            .url("$INNERTUBE_BASE/$path?prettyPrint=false")
            .header("User-Agent", profile.userAgent)
            .header("X-YouTube-Client-Name", profile.clientId.toString())
            .header("X-YouTube-Client-Version", profile.version)
            .post(body.toString().toRequestBody(JSON_MEDIA_TYPE))
        if (!cookie.isNullOrBlank()) {
            requestBuilder.header("Cookie", cookie)
        }
        return client.newCall(requestBuilder.build()).await().use { response ->
            if (!response.isSuccessful) {
                throw IOException("HTTP ${response.code} from the YouTube API.")
            }
            val text = response.body?.string().orEmpty()
            if (text.isBlank()) {
                throw IOException("Empty response from the YouTube API.")
            }
            json.parseToJsonElement(text).jsonObject
        }
    }

    private fun resolveCookies(headers: Map<String, String>?): String? {
        val raw = headers?.entries
            ?.firstOrNull { it.key.equals("Cookie", ignoreCase = true) }
            ?.value
            ?.trim()
        if (raw.isNullOrEmpty()) return null
        // A raw cookie header (SID=...; HSID=...) is used as-is. Anything else
        // is treated as a path to a Netscape cookies.txt export.
        if (raw.contains("=") || raw.contains(";")) return raw
        val file = File(raw)
        if (!file.isFile) return raw
        return parseNetscapeCookies(file)
    }

    private fun parseNetscapeCookies(file: File): String? {
        val pairs = file.readLines().mapNotNull { line ->
            val trimmed = line.trim()
            if (trimmed.isEmpty() || trimmed.startsWith("#")) return@mapNotNull null
            val fields = trimmed.split('\t')
            if (fields.size < 7) return@mapNotNull null
            val domain = fields[0]
            if (!domain.contains("youtube.com") && !domain.contains("google.com")) {
                return@mapNotNull null
            }
            "${fields[5]}=${fields[6]}"
        }
        return pairs.takeIf { it.isNotEmpty() }?.joinToString("; ")
    }

    private fun kotlinx.serialization.json.JsonObjectBuilder.putClientFields(profile: ClientProfile) {
        put("clientName", profile.name)
        put("clientVersion", profile.version)
        put("hl", "en")
        put("gl", "US")
        put("userAgent", profile.userAgent)
        put("utcOffsetMinutes", 0)
        profile.androidSdkVersion?.let { put("androidSdkVersion", it) }
        profile.deviceMake?.let { put("deviceMake", it) }
        profile.deviceModel?.let { put("deviceModel", it) }
        profile.osName?.let { put("osName", it) }
        profile.osVersion?.let { put("osVersion", it) }
    }

    private data class ClientProfile(
        val name: String,
        val clientId: Int,
        val version: String,
        val userAgent: String,
        val androidSdkVersion: Int? = null,
        val deviceMake: String? = null,
        val deviceModel: String? = null,
        val osName: String? = null,
        val osVersion: String? = null,
    )

    private companion object {
        const val INNERTUBE_BASE = "https://www.youtube.com/youtubei/v1"
        const val MAX_VIDEO_HEIGHT = 1080
        const val MAX_PLAYLIST_ENTRIES = 500
        const val MAX_PLAYLIST_PAGES = 20
        const val CHANNEL_VIDEOS_TAB_PARAMS = "EgZ2aWRlb3PyBgQKAjoA"
        val JSON_MEDIA_TYPE = "application/json; charset=utf-8".toMediaType()

        // Ordered fallbacks. These mirror the official app clients; if YouTube
        // blocks one, the next one is tried before giving up.
        val clientProfiles = listOf(
            ClientProfile(
                name = "ANDROID_VR",
                clientId = 28,
                version = "1.62.27",
                userAgent = "com.google.android.apps.youtube.vr.oculus/1.62.27 (Linux; U; Android 12; GB) gzip",
                androidSdkVersion = 32,
                deviceMake = "Oculus",
                deviceModel = "Quest 3",
                osName = "Android",
                osVersion = "12",
            ),
            ClientProfile(
                name = "IOS",
                clientId = 5,
                version = "20.10.4",
                userAgent = "com.google.ios.youtube/20.10.4 (iPhone16,3; U; CPU iOS 18_3_2 like Mac OS X;)",
                deviceMake = "Apple",
                deviceModel = "iPhone16,3",
                osName = "iPhone",
                osVersion = "18.3.2.14",
            ),
            ClientProfile(
                name = "ANDROID",
                clientId = 3,
                version = "20.10.38",
                userAgent = "com.google.android.youtube/20.10.38 (Linux; U; Android 14; GB) gzip",
                androidSdkVersion = 34,
                osName = "Android",
                osVersion = "14",
            ),
        )

        val browseProfile = ClientProfile(
            name = "WEB",
            clientId = 1,
            version = "2.20250201.00.00",
            userAgent = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/132.0.0.0 Safari/537.36",
        )
    }
}
