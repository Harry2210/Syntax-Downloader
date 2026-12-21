package com.syntaxdownloader.downloader.downloaditem.ytdlp

import arrow.core.Option
import arrow.core.getOrElse
import com.syntaxdownloader.downloader.downloaditem.DownloadStatus
import com.syntaxdownloader.downloader.downloaditem.IDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.IDownloadItem
import com.syntaxdownloader.downloader.downloaditem.http.IHttpBasedDownloadCredentials
import com.syntaxdownloader.util.HttpUrlUtils
import kotlinx.serialization.Serializable

@Serializable
data class YtDlpDownloadItem(
    override var id: Long,
    override var folder: String,
    override var name: String,
    override var link: String,
    override var contentLength: Long = IDownloadItem.LENGTH_UNKNOWN,
    override var downloadPage: String? = null,
    override var dateAdded: Long,
    override var startTime: Long? = null,
    override var completeTime: Long? = null,
    override var status: DownloadStatus = DownloadStatus.Added,
    override var preferredConnectionCount: Int? = null,
    override var speedLimit: Long = 0,
    override var fileChecksum: String? = null,
    override var headers: Map<String, String>? = null,
    override var username: String? = null,
    override var password: String? = null,
    override var userAgent: String? = null,
    var duration: Double? = null,
    /** Maximum video height, null means the default (best up to 1080p). */
    var videoQualityHeight: Int? = null,
    /** When true only the audio stream is downloaded. */
    var audioOnly: Boolean = false,
) : IDownloadItem, IYtDlpCredentials {
    override fun copy(
        id: Option<Long>,
        folder: Option<String>,
        name: Option<String>,
        link: Option<String>,
        contentLength: Option<Long>,
        downloadPage: Option<String?>,
        dateAdded: Option<Long>,
        startTime: Option<Long?>,
        completeTime: Option<Long?>,
        status: Option<DownloadStatus>,
        preferredConnectionCount: Option<Int?>,
        speedLimit: Option<Long>,
        fileChecksum: Option<String?>,
    ): IDownloadItem {
        return copy(
            id = id.getOrElse { this.id },
            folder = folder.getOrElse { this.folder },
            name = name.getOrElse { this.name },
            link = link.getOrElse { this.link },
            contentLength = contentLength.getOrElse { this.contentLength },
            downloadPage = downloadPage.getOrElse { this.downloadPage },
            dateAdded = dateAdded.getOrElse { this.dateAdded },
            startTime = startTime.getOrElse { this.startTime },
            completeTime = completeTime.getOrElse { this.completeTime },
            status = status.getOrElse { this.status },
            preferredConnectionCount = preferredConnectionCount.getOrElse { this.preferredConnectionCount },
            speedLimit = speedLimit.getOrElse { this.speedLimit },
            fileChecksum = fileChecksum.getOrElse { this.fileChecksum },
        )
    }

    override fun copy(
        link: Option<String>,
        downloadPage: Option<String?>,
    ): YtDlpDownloadItem {
        return copy(
            link = link.getOrElse { this.link },
            downloadPage = downloadPage.getOrElse { this.downloadPage },
        )
    }

    override fun validateItem() {
        validateCredentials()
    }

    override fun withCredentials(credentials: IDownloadCredentials): YtDlpDownloadItem {
        return if (credentials is IYtDlpCredentials) {
            withYtDlpCredentials(credentials)
        } else {
            this
        }
    }

    override fun validateCredentials() {
        require(HttpUrlUtils.isValidUrl(link)) {
            "url is not valid"
        }
    }

    companion object {
        fun createWithCredentials(
            credentials: IYtDlpCredentials,
            id: Long,
            folder: String,
            name: String,
            contentLength: Long = IDownloadItem.LENGTH_UNKNOWN,
            dateAdded: Long = 0,
            startTime: Long? = null,
            completeTime: Long? = null,
            status: DownloadStatus = DownloadStatus.Added,
            preferredConnectionCount: Int? = null,
            speedLimit: Long = 0,
            fileChecksum: String? = null,
            duration: Double? = null,
            videoQualityHeight: Int? = null,
            audioOnly: Boolean = false,
        ): YtDlpDownloadItem {
            return YtDlpDownloadItem(
                link = credentials.link,
                headers = credentials.headers,
                username = credentials.username,
                password = credentials.password,
                downloadPage = credentials.downloadPage,
                userAgent = credentials.userAgent,
                id = id,
                folder = folder,
                name = name,
                contentLength = contentLength,
                dateAdded = dateAdded,
                startTime = startTime,
                completeTime = completeTime,
                status = status,
                preferredConnectionCount = preferredConnectionCount,
                speedLimit = speedLimit,
                fileChecksum = fileChecksum,
                duration = duration,
                videoQualityHeight = videoQualityHeight,
                audioOnly = audioOnly,
            )
        }
    }
}

private fun YtDlpDownloadItem.withYtDlpCredentials(credentials: IHttpBasedDownloadCredentials) = apply {
    link = credentials.link
    headers = credentials.headers
    username = credentials.username
    password = credentials.password
    downloadPage = credentials.downloadPage
    userAgent = credentials.userAgent
}

fun YtDlpDownloadItem.applyFrom(other: YtDlpDownloadItem) {
    link = other.link
    headers = other.headers
    username = other.username
    password = other.password
    downloadPage = other.downloadPage
    userAgent = other.userAgent
    id = other.id
    folder = other.folder
    name = other.name
    contentLength = other.contentLength
    dateAdded = other.dateAdded
    startTime = other.startTime
    completeTime = other.completeTime
    status = other.status
    preferredConnectionCount = other.preferredConnectionCount
    speedLimit = other.speedLimit
    fileChecksum = other.fileChecksum
    duration = other.duration
    videoQualityHeight = other.videoQualityHeight
    audioOnly = other.audioOnly
}
