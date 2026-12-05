package com.syntaxdownloader.desktop.pages.home

import com.syntaxdownloader.shared.pagemanager.EditDownloadDialogManager
import com.syntaxdownloader.shared.pagemanager.FileChecksumDialogManager
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.shared.pagemanager.DownloadDialogManager
import com.syntaxdownloader.shared.pages.home.AbstractDownloadActions
import com.syntaxdownloader.shared.util.DownloadSystem
import com.syntaxdownloader.shared.util.category.CategoryManager
import com.syntaxdownloader.shared.util.ui.icon.MyIcons
import com.syntaxdownloader.downloader.monitor.IDownloadItemState
import com.syntaxdownloader.downloader.queue.QueueManager
import com.syntaxdownloader.util.compose.action.MenuItem
import com.syntaxdownloader.util.compose.action.buildMenu
import com.syntaxdownloader.util.compose.action.simpleAction
import com.syntaxdownloader.util.compose.asStringSource
import com.syntaxdownloader.util.osfileutil.FileUtils
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.launch

class DesktopDownloadActions(
    scope: CoroutineScope,
    downloadSystem: DownloadSystem,
    downloadDialogManager: DownloadDialogManager,
    editDownloadDialogManager: EditDownloadDialogManager,
    fileChecksumDialogManager: FileChecksumDialogManager,
    selections: StateFlow<List<IDownloadItemState>>,
    queueManager: QueueManager,
    categoryManager: CategoryManager,
    openFile: (Long) -> Unit,
    openWith: (Long) -> Unit,
    requestDelete: (List<Long>) -> Unit,
    mainItem: StateFlow<Long?>,
    requestShowQRCode: (List<Long>) -> Unit,
    private val openFolder: (Long) -> Unit,
) : AbstractDownloadActions(
    scope = scope,
    downloadSystem = downloadSystem,
    downloadDialogManager = downloadDialogManager,
    editDownloadDialogManager = editDownloadDialogManager,
    fileChecksumDialogManager = fileChecksumDialogManager,
    selections = selections,
    queueManager = queueManager,
    categoryManager = categoryManager,
    openFile = openFile,
    openWith = openWith,
    requestDelete = requestDelete,
    mainItem = mainItem,
    requestShowQR = requestShowQRCode,
) {
    val openFolderAction = simpleAction(
        title = Res.string.open_folder.asStringSource(),
        icon = MyIcons.folderOpen,
        onActionPerformed = {
            scope.launch {
                val d = defaultItem.value ?: return@launch
                openFolder(d.id)
            }
        }
    )

    val menu: List<MenuItem> = buildMenu {
        +openFileAction
        if (FileUtils.isOpenFileWithSupported) {
            +openWithAction
        }
        +openFolderAction
        +resumeAction
        +pauseAction
        separator()
        +deleteAction
        +reDownloadAction
        separator()
        +moveToQueueItems
        +moveToCategoryAction
        separator()
        subMenu(Res.string.copy.asStringSource(), MyIcons.copy) {
            +copyDownloadLinkAction
            +copyDownloadCredentialsAsJsonAction
            +copyDownloadCredentialsAsCurlAction
            +copyDownloadCredentialsAsQRAction
        }
        +editDownloadAction
        +fileChecksumAction
        +openDownloadDialogAction
    }
}
