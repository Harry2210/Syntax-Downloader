package com.syntaxdownloader.shared.downloaderinui.ytdlp

import com.syntaxdownloader.downloader.downloaditem.IDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.ytdlp.IYtDlpCredentials
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadItem
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadJob
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloader
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpResponseInfo
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpUrlUtils
import com.syntaxdownloader.downloader.monitor.ProcessingDownloadItemFactoryInputs
import com.syntaxdownloader.downloader.monitor.ProcessingDownloadItemState
import com.syntaxdownloader.downloader.monitor.RangeBasedProcessingDownloadItemState
import com.syntaxdownloader.downloader.monitor.UiRangedPart
import com.syntaxdownloader.shared.downloaderinui.BasicDownloadItem
import com.syntaxdownloader.shared.downloaderinui.DownloadSize
import com.syntaxdownloader.shared.downloaderinui.DownloaderInUi
import com.syntaxdownloader.shared.downloaderinui.edit.DownloadConflictDetector
import com.syntaxdownloader.shared.downloaderinui.edit.EditDownloadChecker
import com.syntaxdownloader.shared.downloaderinui.ytdlp.add.YtDlpNewDownloadInputs
import com.syntaxdownloader.shared.downloaderinui.ytdlp.add.YtDlpNewDownloadUiChecker
import com.syntaxdownloader.shared.downloaderinui.ytdlp.edit.YtDlpEditDownloadChecker
import com.syntaxdownloader.shared.downloaderinui.ytdlp.edit.YtDlpEditDownloadInputs
import com.syntaxdownloader.shared.util.DownloadSystem
import com.syntaxdownloader.shared.util.SizeAndSpeedUnitProvider
import com.syntaxdownloader.util.compose.StringSource
import com.syntaxdownloader.util.compose.asStringSource
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.flow.MutableStateFlow

class YtDlpDownloaderInUi(
    downloader: YtDlpDownloader,
    private val sizeAndSpeedUnitProvider: SizeAndSpeedUnitProvider,
) : DownloaderInUi<
    YtDlpDownloadCredentials,
    YtDlpResponseInfo,
    DownloadSize.Bytes,
    YtDlpLinkChecker,
    YtDlpDownloadItem,
    YtDlpNewDownloadInputs,
    YtDlpEditDownloadInputs,
    YtDlpItemToCredentialMapper,
    YtDlpDownloadJob,
    YtDlpDownloader,
    >(downloader) {

    override fun newDownloadUiChecker(
        initialCredentials: YtDlpDownloadCredentials,
        initialFolder: String,
        initialName: String,
        downloadSystem: DownloadSystem,
        scope: CoroutineScope,
    ): YtDlpNewDownloadUiChecker {
        return YtDlpNewDownloadUiChecker(
            initialCredentials = initialCredentials,
            linkCheckerFactory = this,
            initialFolder = initialFolder,
            initialName = initialName,
            downloadSystem = downloadSystem,
            scope = scope,
        )
    }

    override fun createNewDownloadInputs(
        initialCredentials: YtDlpDownloadCredentials,
        initialFolder: String,
        initialName: String,
        downloadSystem: DownloadSystem,
        scope: CoroutineScope,
    ): YtDlpNewDownloadInputs {
        val downloadUiChecker = newDownloadUiChecker(
            initialCredentials = initialCredentials,
            initialFolder = initialFolder,
            initialName = initialName,
            downloadSystem = downloadSystem,
            scope = scope,
        )
        return YtDlpNewDownloadInputs(
            downloadUiChecker = downloadUiChecker,
            scope = scope,
            sizeAndSpeedUnitProvider = sizeAndSpeedUnitProvider,
        )
    }

    override fun createEditDownloadInputs(
        currentDownloadItem: MutableStateFlow<YtDlpDownloadItem>,
        editedDownloadItem: MutableStateFlow<YtDlpDownloadItem>,
        conflictDetector: DownloadConflictDetector,
        scope: CoroutineScope,
    ): YtDlpEditDownloadInputs {
        return YtDlpEditDownloadInputs(
            currentDownloadItem = currentDownloadItem,
            editedDownloadItem = editedDownloadItem,
            mapper = YtDlpItemToCredentialMapper(),
            conflictDetector = conflictDetector,
            linkCheckerFactory = this,
            editDownloadCheckerFactory = this,
            scope = scope,
            sizeAndSpeedUnitProvider = sizeAndSpeedUnitProvider,
        )
    }

    override fun acceptDownloadCredentials(item: IDownloadCredentials): Boolean {
        return item is IYtDlpCredentials
    }

    override fun supportsThisLink(link: String): Boolean {
        return YtDlpUrlUtils.isYouTubeVideoUrl(link) || YtDlpUrlUtils.isYouTubeCollectionUrl(link)
    }

    override fun canExpandLink(link: String): Boolean {
        return YtDlpUrlUtils.isYouTubeCollectionUrl(link)
    }

    override suspend fun expandLink(link: String): List<String> {
        return downloader.toolsManager.expandLink(link)
    }

    override fun createMinimumCredentials(link: String): YtDlpDownloadCredentials {
        return YtDlpDownloadCredentials(link = link)
    }

    override fun createBareDownloadItem(
        credentials: YtDlpDownloadCredentials,
        basicDownloadItem: BasicDownloadItem,
    ): YtDlpDownloadItem {
        return YtDlpDownloadItem.createWithCredentials(
            credentials = credentials,
            id = -1,
            folder = basicDownloadItem.folder,
            name = basicDownloadItem.name,
            contentLength = basicDownloadItem.contentLength,
            preferredConnectionCount = basicDownloadItem.preferredConnectionCount,
            speedLimit = basicDownloadItem.speedLimit,
            fileChecksum = basicDownloadItem.fileChecksum,
        )
    }

    override fun createProcessingDownloadItemState(
        props: ProcessingDownloadItemFactoryInputs<YtDlpDownloadJob>,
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
            supportResume = true,
            downloadLink = downloadItem.link,
            isWaiting = props.isWaiting,
        )
    }

    override val name: StringSource = "YouTube / Video".asStringSource()

    override fun createLinkChecker(initialCredentials: YtDlpDownloadCredentials): YtDlpLinkChecker {
        return YtDlpLinkChecker(
            initialCredentials = initialCredentials,
            toolsManager = downloader.toolsManager,
        )
    }

    override fun createEditDownloadChecker(
        currentDownloadItem: MutableStateFlow<YtDlpDownloadItem>,
        editedDownloadItem: MutableStateFlow<YtDlpDownloadItem>,
        linkChecker: YtDlpLinkChecker,
        conflictDetector: DownloadConflictDetector,
        scope: CoroutineScope,
    ): EditDownloadChecker<YtDlpDownloadItem, YtDlpDownloadCredentials, YtDlpResponseInfo, DownloadSize.Bytes, YtDlpLinkChecker> {
        return YtDlpEditDownloadChecker(
            currentDownloadItem = currentDownloadItem,
            editedDownloadItem = editedDownloadItem,
            conflictDetector = conflictDetector,
            scope = scope,
            linkChecker = linkChecker,
        )
    }
}
