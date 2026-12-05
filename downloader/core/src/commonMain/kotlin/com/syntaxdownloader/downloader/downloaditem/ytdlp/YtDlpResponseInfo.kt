package com.syntaxdownloader.downloader.downloaditem.ytdlp

import com.syntaxdownloader.downloader.connection.IResponseInfo
import com.syntaxdownloader.downloader.downloaditem.IDownloadItem

data class YtDlpResponseInfo(
    val title: String? = null,
    val contentLength: Long = IDownloadItem.LENGTH_UNKNOWN,
    val duration: Double? = null,
    val webpageUrl: String? = null,
    override val unsuccessFullException: Throwable? = null,
) : IResponseInfo {
    override val isSuccessFul: Boolean = unsuccessFullException == null
    override val requiresAuth: Boolean = false
    override val requireBasicAuth: Boolean = false
    override val resumeSupport: Boolean = true
    override val isWebPage: Boolean = false
}
