package com.syntaxdownloader.downloader.downloaditem.ytdlp

import com.syntaxdownloader.downloader.DownloadManager
import com.syntaxdownloader.downloader.Downloader
import com.syntaxdownloader.downloader.downloaditem.IDownloadItem
import kotlinx.serialization.KSerializer
import kotlin.reflect.KClass

class YtDlpDownloader(
    toolsManager: Lazy<YtDlpToolsManager>,
) : Downloader<YtDlpDownloadItem, YtDlpDownloadJob, YtDlpDownloadCredentials> {

    val toolsManager: YtDlpToolsManager by toolsManager

    override fun createJob(
        item: YtDlpDownloadItem,
        downloadManager: DownloadManager,
    ): YtDlpDownloadJob {
        return YtDlpDownloadJob(
            downloadItem = item,
            downloadManager = downloadManager,
            toolsManager = toolsManager,
        )
    }

    override fun accept(item: IDownloadItem): Boolean = item is YtDlpDownloadItem

    override val downloadItemClass: KClass<YtDlpDownloadItem> = YtDlpDownloadItem::class
    override val downloadCredentialsClass: KClass<YtDlpDownloadCredentials> = YtDlpDownloadCredentials::class
    override val downloadJobClass: KClass<YtDlpDownloadJob> = YtDlpDownloadJob::class
    override val downloadItemSerializer: KSerializer<YtDlpDownloadItem> = YtDlpDownloadItem.serializer()
    override val downloadCredentialsSerializer: KSerializer<YtDlpDownloadCredentials> =
        YtDlpDownloadCredentials.serializer()

    override fun convertToCredentials(item: YtDlpDownloadItem): YtDlpDownloadCredentials {
        return YtDlpDownloadCredentials.from(item)
    }
}
