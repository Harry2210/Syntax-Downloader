package com.syntaxdownloader.shared.downloaderinui.ytdlp

import com.syntaxdownloader.downloader.downloaditem.IDownloadItem
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpResponseInfo
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpToolsManager
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpUrlUtils
import com.syntaxdownloader.shared.downloaderinui.DownloadSize
import com.syntaxdownloader.shared.downloaderinui.LinkChecker
import com.syntaxdownloader.shared.util.FilenameFixer
import com.syntaxdownloader.util.flow.mapStateFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.update

class YtDlpLinkChecker(
    initialCredentials: YtDlpDownloadCredentials,
    private val toolsManager: YtDlpToolsManager,
) : LinkChecker<YtDlpDownloadCredentials, YtDlpResponseInfo, DownloadSize.Bytes>(initialCredentials) {
    private val _suggestedName = MutableStateFlow<String?>(null)
    override val suggestedName: StateFlow<String?> = _suggestedName.asStateFlow()

    private val _length = MutableStateFlow<Long?>(null)
    override val downloadSize: StateFlow<DownloadSize.Bytes?> = _length.mapStateFlow {
        it?.let(DownloadSize::Bytes)
    }

    override fun infoUpdated(responseInfo: YtDlpResponseInfo?) {
        val rawTitle = responseInfo?.title?.trim()?.takeIf { it.isNotEmpty() }
        val fixedName = rawTitle?.let { title ->
            val sanitized = FilenameFixer.fix(title).ifBlank { "youtube-video" }
            if (sanitized.endsWith(".mp4", ignoreCase = true)) sanitized else "$sanitized.mp4"
        }
        val length = responseInfo
            ?.takeIf { it.isSuccessFul && it.contentLength != IDownloadItem.LENGTH_UNKNOWN }
            ?.contentLength
        _suggestedName.update { fixedName }
        _length.update { length }
    }

    override suspend fun actualCheck(credentials: YtDlpDownloadCredentials): YtDlpResponseInfo {
        if (YtDlpUrlUtils.isYouTubeCollectionUrl(credentials.link)) {
            return YtDlpResponseInfo(
                webpageUrl = credentials.link,
                unsuccessFullException = IllegalStateException(
                    "This is a playlist or channel link. Send it from the browser or use the batch download page to add all of its videos."
                ),
            )
        }
        return toolsManager.probeVideo(credentials)
    }
}
