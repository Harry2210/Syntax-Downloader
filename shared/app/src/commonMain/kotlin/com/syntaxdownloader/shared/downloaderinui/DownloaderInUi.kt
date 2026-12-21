package com.syntaxdownloader.shared.downloaderinui

import com.syntaxdownloader.shared.downloaderinui.add.NewDownloadInputs
import com.syntaxdownloader.shared.downloaderinui.add.NewDownloadInputsFactory
import com.syntaxdownloader.shared.downloaderinui.add.NewDownloadUiChecker
import com.syntaxdownloader.shared.downloaderinui.edit.EditDownloadCheckerFactory
import com.syntaxdownloader.shared.downloaderinui.edit.EditDownloadInputs
import com.syntaxdownloader.shared.downloaderinui.edit.EditDownloadInputsFactory
import com.syntaxdownloader.shared.util.DownloadSystem
import com.syntaxdownloader.downloader.Downloader
import com.syntaxdownloader.downloader.connection.IResponseInfo
import com.syntaxdownloader.downloader.downloaditem.DownloadJob
import com.syntaxdownloader.downloader.downloaditem.IDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.IDownloadItem
import com.syntaxdownloader.downloader.monitor.CompletedDownloadItemState
import com.syntaxdownloader.downloader.monitor.DownloadItemStateFactory
import com.syntaxdownloader.downloader.monitor.ProcessingDownloadItemFactoryInputs
import com.syntaxdownloader.downloader.monitor.ProcessingDownloadItemState
import com.syntaxdownloader.util.compose.StringSource
import kotlinx.coroutines.CoroutineScope

/**
 * This is a class that represent a downloader implementation details tight to the Application not just the downloader logic
 * including ui, component factories and every thing that app need work with
 */
abstract class DownloaderInUi<
        TCredentials : IDownloadCredentials,
        TResponseInfo : IResponseInfo,
        TDownloadSize : DownloadSize,
        TLinkChecker : LinkChecker<TCredentials, TResponseInfo, TDownloadSize>,
        TDownloadItem : IDownloadItem,
        TNewDownloadInputs : NewDownloadInputs<TDownloadItem, TCredentials, TResponseInfo, TDownloadSize, TLinkChecker>,
        TEditDownloadInputs : EditDownloadInputs<TDownloadItem, TCredentials, TResponseInfo, TDownloadSize, TLinkChecker, TCredentialAndItemMapper>,
        TCredentialAndItemMapper : CredentialAndItemMapper<TCredentials, TDownloadItem>,
        TDownloadJob : DownloadJob,
        TDownloader : Downloader<TDownloadItem, TDownloadJob, TCredentials>
        >(
    val downloader: TDownloader
) :
    LinkCheckerFactory<TCredentials, TResponseInfo, TDownloadSize, TLinkChecker>,
    EditDownloadCheckerFactory<TDownloadItem, TCredentials, TResponseInfo, TDownloadSize, TLinkChecker>,
    NewDownloadInputsFactory<TDownloadItem, TCredentials, TResponseInfo, TDownloadSize, TLinkChecker, TNewDownloadInputs>,
    EditDownloadInputsFactory<TDownloadItem, TCredentials, TResponseInfo, TDownloadSize, TLinkChecker, TCredentialAndItemMapper, TEditDownloadInputs>,
    DownloadItemStateFactory<TDownloadItem, TDownloadJob> {
    abstract fun newDownloadUiChecker(
        initialCredentials: TCredentials,
        initialFolder: String,
        initialName: String,
        downloadSystem: DownloadSystem,
        scope: CoroutineScope,
    ): NewDownloadUiChecker<TCredentials, TResponseInfo, TDownloadSize, TLinkChecker>


    abstract fun acceptDownloadCredentials(item: IDownloadCredentials): Boolean
    abstract fun supportsThisLink(link: String): Boolean

    /**
     * True when [link] points to a collection (playlist, channel, ...) that
     * this downloader can expand into individual downloads.
     */
    open fun canExpandLink(link: String): Boolean = false

    /**
     * Expands a collection link into individual download links. Downloaders
     * that don't support expansion return the link unchanged.
     */
    open suspend fun expandLink(link: String): List<String> = listOf(link)

    abstract fun createMinimumCredentials(link: String): TCredentials
    abstract fun createBareDownloadItem(
        credentials: TCredentials,
        basicDownloadItem: BasicDownloadItem
    ): TDownloadItem

    abstract override fun createProcessingDownloadItemState(
        props: ProcessingDownloadItemFactoryInputs<TDownloadJob>,
    ): ProcessingDownloadItemState

    override fun createCompletedDownloadItemState(
        downloadItem: TDownloadItem,
    ): CompletedDownloadItemState {
        return CompletedDownloadItemState.fromDownloadItem(downloadItem)
    }

    abstract val name: StringSource
}
