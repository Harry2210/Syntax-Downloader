package com.syntaxdownloader.desktop.pages.addDownload.multiple

import com.syntaxdownloader.shared.ui.widget.table.customtable.TableState
import com.syntaxdownloader.shared.util.DownloadSystem
import com.syntaxdownloader.desktop.repository.AppRepository
import com.syntaxdownloader.shared.downloaderinui.DownloaderInUiRegistry
import com.syntaxdownloader.shared.pagemanager.CategoryDialogManager
import com.syntaxdownloader.shared.pages.adddownload.multiple.BaseAddMultiDownloadComponent
import com.syntaxdownloader.shared.pages.adddownload.multiple.OnRequestAddMultipleItem
import com.syntaxdownloader.shared.pages.adddownload.multiple.OnRequestDownloadMultipleItem
import com.syntaxdownloader.shared.storage.ILastSavedLocationsStorage
import com.syntaxdownloader.shared.storage.ISelectQueueStorage
import com.syntaxdownloader.shared.util.FileIconProvider
import com.syntaxdownloader.shared.util.category.CategoryManager
import com.syntaxdownloader.shared.util.perhostsettings.PerHostSettingsManager
import com.arkivanov.decompose.ComponentContext
import com.syntaxdownloader.downloader.queue.QueueManager

class DesktopAddMultiDownloadComponent(
    ctx: ComponentContext,
    id: String,
    onRequestClose: () -> Unit,
    onRequestAddMultipleItem: OnRequestAddMultipleItem,
    onRequestDownloadMultipleItem: OnRequestDownloadMultipleItem,
    private val categoryDialogManager: CategoryDialogManager,
    lastSavedLocationsStorage: ILastSavedLocationsStorage,
    selectQueueStorage: ISelectQueueStorage,
    perHostSettingsManager: PerHostSettingsManager, downloadSystem: DownloadSystem,
    fileIconProvider: FileIconProvider,
    appRepository: AppRepository,
    downloaderInUiRegistry: DownloaderInUiRegistry,
    queueManager: QueueManager,
    categoryManager: CategoryManager,
) : BaseAddMultiDownloadComponent(
    ctx = ctx,
    id = id,
    lastSavedLocationsStorage = lastSavedLocationsStorage,
    selectQueueStorage = selectQueueStorage,
    onRequestAddMultipleItem = onRequestAddMultipleItem,
    onRequestDownloadMultipleItem = onRequestDownloadMultipleItem,
    onRequestClose = onRequestClose,
    perHostSettingsManager = perHostSettingsManager,
    downloadSystem = downloadSystem,
    appRepository = appRepository,
    fileIconProvider = fileIconProvider,
    downloaderInUiRegistry = downloaderInUiRegistry,
    queueManager = queueManager,
    categoryManager = categoryManager,
) {
    override fun getCategoryPageManager(): CategoryDialogManager {
        return categoryDialogManager
    }
    val tableState = TableState(
        cells = AddMultiItemTableCells.all(),
        forceVisibleCells = listOf(
            AddMultiItemTableCells.Check,
            AddMultiItemTableCells.Name,
        )
    )
}

