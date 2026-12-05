package com.syntaxdownloader.shared.downloaderinui.http

import com.syntaxdownloader.shared.downloaderinui.BasicDownloadItem
import com.syntaxdownloader.shared.downloaderinui.DownloaderInUi
import com.syntaxdownloader.shared.downloaderinui.DownloadSize
import com.syntaxdownloader.shared.downloaderinui.edit.DownloadConflictDetector
import com.syntaxdownloader.shared.downloaderinui.http.add.HttpNewDownloadUiChecker
import com.syntaxdownloader.shared.downloaderinui.http.add.HttpLinkChecker
import com.syntaxdownloader.shared.downloaderinui.http.add.HttpNewDownloadInputs
import com.syntaxdownloader.shared.downloaderinui.http.edit.HttpEditDownloadChecker
import com.syntaxdownloader.shared.downloaderinui.http.edit.HttpEditDownloadInputs
import com.syntaxdownloader.shared.util.SizeAndSpeedUnitProvider
import com.syntaxdownloader.shared.util.DownloadSystem
import com.syntaxdownloader.downloader.connection.response.HttpResponseInfo
import com.syntaxdownloader.downloader.downloaditem.IDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.http.HttpDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.http.HttpDownloadItem
import com.syntaxdownloader.downloader.downloaditem.http.HttpDownloadJob
import com.syntaxdownloader.downloader.downloaditem.http.HttpDownloader
import com.syntaxdownloader.downloader.downloaditem.http.IHttpDownloadCredentials
import com.syntaxdownloader.downloader.monitor.ProcessingDownloadItemFactoryInputs
import com.syntaxdownloader.downloader.monitor.ProcessingDownloadItemState
import com.syntaxdownloader.downloader.monitor.RangeBasedProcessingDownloadItemState
import com.syntaxdownloader.downloader.monitor.UiRangedPart
import com.syntaxdownloader.util.HttpUrlUtils
import com.syntaxdownloader.util.compose.StringSource
import com.syntaxdownloader.util.compose.asStringSource
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.flow.MutableStateFlow

class HttpDownloaderInUi(
    httpDownloader: HttpDownloader,
    private val sizeAndSpeedUnitProvider: SizeAndSpeedUnitProvider,
) : DownloaderInUi<HttpDownloadCredentials, HttpResponseInfo, DownloadSize.Bytes, HttpLinkChecker, HttpDownloadItem, HttpNewDownloadInputs, HttpEditDownloadInputs, HttpCredentialsToItemMapper, HttpDownloadJob, HttpDownloader>(
    downloader = httpDownloader
) {
    override fun createLinkChecker(initialCredentials: HttpDownloadCredentials): HttpLinkChecker {
        return HttpLinkChecker(
            initialCredentials,
            downloader.httpDownloaderClient,
        )
    }

    override fun newDownloadUiChecker(
        initialCredentials: HttpDownloadCredentials,
        initialFolder: String,
        initialName: String,
        downloadSystem: DownloadSystem,
        scope: CoroutineScope,
    ): HttpNewDownloadUiChecker {
        return HttpNewDownloadUiChecker(
            initialCredentials = initialCredentials,
            linkCheckerFactory = this,
            initialFolder = initialFolder,
            initialName = initialName,
            downloadSystem = downloadSystem,
            scope = scope,
        )
    }

    override fun createNewDownloadInputs(
        initialCredentials: HttpDownloadCredentials,
        initialFolder: String,
        initialName: String,
        downloadSystem: DownloadSystem,
        scope: CoroutineScope
    ): HttpNewDownloadInputs {
        val downloadUiChecker = newDownloadUiChecker(
            initialCredentials,
            initialFolder,
            initialName,
            downloadSystem,
            scope,
        )
        return HttpNewDownloadInputs(
            downloadUiChecker = downloadUiChecker,
            scope = scope,
            sizeAndSpeedUnitProvider = sizeAndSpeedUnitProvider
        )
    }

    override fun createEditDownloadInputs(
        currentDownloadItem: MutableStateFlow<HttpDownloadItem>,
        editedDownloadItem: MutableStateFlow<HttpDownloadItem>,
        conflictDetector: DownloadConflictDetector,
        scope: CoroutineScope
    ): HttpEditDownloadInputs {
        return HttpEditDownloadInputs(
            currentDownloadItem = currentDownloadItem,
            editedDownloadItem = editedDownloadItem,
            sizeAndSpeedUnitProvider = sizeAndSpeedUnitProvider,
            mapper = HttpCredentialsToItemMapper,
            conflictDetector = conflictDetector,
            scope = scope,
            linkCheckerFactory = this,
            editDownloadCheckerFactory = this,
        )
    }

    override fun acceptDownloadCredentials(item: IDownloadCredentials): Boolean {
        return item is IHttpDownloadCredentials
    }

    override fun supportsThisLink(link: String): Boolean {
        return HttpUrlUtils.isValidUrl(link)
    }

    override fun createMinimumCredentials(link: String): HttpDownloadCredentials {
        return HttpDownloadCredentials(link = link)
    }

    override fun createProcessingDownloadItemState(
        props: ProcessingDownloadItemFactoryInputs<HttpDownloadJob>
    ): ProcessingDownloadItemState {
        val downloadJob = props.downloadJob
        val downloadItem = downloadJob.downloadItem
        val downloadJobStatus = downloadJob.status.value
        val parts = downloadJob.getParts()
        val contentLength = downloadItem.contentLength
        return RangeBasedProcessingDownloadItemState(
            id = downloadItem.id,
            folder = downloadItem.folder,
            name = downloadItem.name,
            contentLength = contentLength,
            dateAdded = downloadItem.dateAdded,
            startTime = downloadItem.startTime ?: -1,
            completeTime = downloadItem.completeTime ?: -1,
            status = downloadJobStatus,
            saveLocation = downloadItem.name,
            parts = parts.map {
                UiRangedPart.fromPart(
                    part = it,
                    totalLength = contentLength,
                )
            },
            speed = props.speed,
            supportResume = downloadJob.supportsConcurrent,
            downloadLink = downloadItem.link,
            isWaiting = props.isWaiting,
        )
    }

    override fun createBareDownloadItem(
        credentials: HttpDownloadCredentials,
        basicDownloadItem: BasicDownloadItem
    ): HttpDownloadItem {
        return HttpDownloadItem.createWithCredentials(
            id = -1,
            credentials = credentials,
            folder = basicDownloadItem.folder,
            name = basicDownloadItem.name,
            contentLength = basicDownloadItem.contentLength,
            preferredConnectionCount = basicDownloadItem.preferredConnectionCount,
            speedLimit = basicDownloadItem.speedLimit,
            fileChecksum = basicDownloadItem.fileChecksum,
        )
    }

    override val name: StringSource = "HTTP".asStringSource()
    override fun createEditDownloadChecker(
        currentDownloadItem: MutableStateFlow<HttpDownloadItem>,
        editedDownloadItem: MutableStateFlow<HttpDownloadItem>,
        linkChecker: HttpLinkChecker,
        conflictDetector: DownloadConflictDetector,
        scope: CoroutineScope
    ): HttpEditDownloadChecker {
        return HttpEditDownloadChecker(
            currentDownloadItem = currentDownloadItem,
            editedDownloadItem = editedDownloadItem,
            linkChecker = linkChecker,
            conflictDetector = conflictDetector,
            scope = scope,
        )
    }
}
