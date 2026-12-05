package com.syntaxdownloader.downloader.downloaditem.ytdlp

import arrow.core.Option
import arrow.core.getOrElse
import com.syntaxdownloader.downloader.downloaditem.IDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.http.IHttpBasedDownloadCredentials
import com.syntaxdownloader.util.HttpUrlUtils
import kotlinx.serialization.SerialName
import kotlinx.serialization.Serializable

interface IYtDlpCredentials : IHttpBasedDownloadCredentials

@Serializable
@SerialName("ytdlp")
data class YtDlpDownloadCredentials(
    override val link: String,
    override val headers: Map<String, String>? = null,
    override val username: String? = null,
    override val password: String? = null,
    override val downloadPage: String? = null,
    override val userAgent: String? = null,
) : IYtDlpCredentials {
    override fun copy(
        link: Option<String>,
        downloadPage: Option<String?>,
    ): IDownloadCredentials {
        return copy(
            link = link.getOrElse { this.link },
            downloadPage = downloadPage.getOrElse { this.downloadPage },
        )
    }

    override fun validateCredentials() {
        require(HttpUrlUtils.isValidUrl(link)) {
            "url is not valid"
        }
    }

    companion object {
        fun from(credentials: IYtDlpCredentials): YtDlpDownloadCredentials {
            return when (credentials) {
                is YtDlpDownloadCredentials -> credentials
                else -> YtDlpDownloadCredentials(
                    link = credentials.link,
                    headers = credentials.headers,
                    username = credentials.username,
                    password = credentials.password,
                    downloadPage = credentials.downloadPage,
                    userAgent = credentials.userAgent,
                )
            }
        }
    }
}
