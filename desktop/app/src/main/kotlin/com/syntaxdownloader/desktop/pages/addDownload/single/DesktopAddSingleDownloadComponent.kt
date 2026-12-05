package com.syntaxdownloader.desktop.pages.addDownload.single

import com.syntaxdownloader.shared.downloaderinui.DownloaderInUi
import com.syntaxdownloader.shared.pagemanager.CategoryDialogManager
import com.syntaxdownloader.shared.pagemanager.DownloadErrorDialogManager
import com.syntaxdownloader.shared.pages.adddownload.AddDownloadCredentialsInUiProps
import com.syntaxdownloader.shared.pages.adddownload.ImportOptions
import com.syntaxdownloader.shared.pages.adddownload.single.BaseAddSingleDownloadComponent
import com.syntaxdownloader.shared.pages.adddownload.single.OnRequestAddSingleItem
import com.syntaxdownloader.shared.pages.adddownload.single.OnRequestDownloadSingleItem
import com.syntaxdownloader.shared.repository.BaseAppRepository
import com.syntaxdownloader.shared.storage.appsettings.BaseAppSettingsStorage
import com.syntaxdownloader.shared.storage.ILastSavedLocationsStorage
import com.syntaxdownloader.shared.storage.ISelectQueueStorage
import com.syntaxdownloader.shared.util.DownloadItemOpener
import com.syntaxdownloader.shared.util.DownloadSystem
import com.syntaxdownloader.shared.util.FileIconProvider
import com.syntaxdownloader.shared.util.category.CategoryManager
import com.syntaxdownloader.shared.util.perhostsettings.PerHostSettingsManager
import com.arkivanov.decompose.ComponentContext
import com.syntaxdownloader.downloader.downloaditem.DownloadJobExtraConfig
import com.syntaxdownloader.downloader.downloaditem.IDownloadCredentials
import com.syntaxdownloader.downloader.queue.QueueManager
import kotlinx.coroutines.CoroutineScope

class DesktopAddSingleDownloadComponent(
    ctx: ComponentContext,
    onRequestClose: () -> Unit,
    onRequestDownload: OnRequestDownloadSingleItem,
    onRequestAddToQueue: OnRequestAddSingleItem,
    openExistingDownload: (Long) -> Unit,
    updateExistingDownloadCredentials: (Long, IDownloadCredentials, DownloadJobExtraConfig?) -> Unit,
    downloadItemOpener: DownloadItemOpener,
    lastSavedLocationsStorage: ILastSavedLocationsStorage,
    selectQueueStorage: ISelectQueueStorage,
    queueManager: QueueManager,
    categoryManager: CategoryManager,
    downloadSystem: DownloadSystem,
    appSettings: BaseAppSettingsStorage,
    iconProvider: FileIconProvider,
    appScope: CoroutineScope,
    appRepository: BaseAppRepository,
    perHostSettingsManager: PerHostSettingsManager,
    importOptions: ImportOptions,
    id: String,
    downloaderInUi: DownloaderInUi<IDownloadCredentials, *, *, *, *, *, *, *, *, *>,
    initialCredentials: AddDownloadCredentialsInUiProps,
    downloadErrorDialogManager: DownloadErrorDialogManager,
    private val categoryDialogManager: CategoryDialogManager,
) : BaseAddSingleDownloadComponent(
    ctx = ctx,
    onRequestClose = onRequestClose,
    onRequestDownload = onRequestDownload,
    onRequestAddToQueue = onRequestAddToQueue,
    openExistingDownload = openExistingDownload,
    updateExistingDownloadCredentials = updateExistingDownloadCredentials,
    downloadItemOpener = downloadItemOpener,
    lastSavedLocationsStorage = lastSavedLocationsStorage,
    selectQueueStorage = selectQueueStorage,
    importOptions = importOptions,
    id = id,
    downloaderInUi = downloaderInUi,
    initialCredentials = initialCredentials,
    queueManager = queueManager,
    categoryManager = categoryManager,
    downloadSystem = downloadSystem,
    appSettings = appSettings,
    iconProvider = iconProvider,
    downloadErrorDialogManager = downloadErrorDialogManager,
    appScope = appScope,
    appRepository = appRepository,
    perHostSettingsManager = perHostSettingsManager,
) {
    override fun getCategoryPageManager(): CategoryDialogManager {
        return categoryDialogManager
    }
}
