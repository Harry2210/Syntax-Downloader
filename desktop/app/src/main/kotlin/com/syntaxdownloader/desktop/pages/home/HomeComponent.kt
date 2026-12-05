package com.syntaxdownloader.desktop.pages.home

import com.syntaxdownloader.desktop.*
import com.syntaxdownloader.desktop.actions.*
import com.syntaxdownloader.desktop.pages.home.sections.DownloadListCells
import com.syntaxdownloader.desktop.storage.PageStatesStorage
import com.syntaxdownloader.shared.util.ui.icon.MyIcons
import com.syntaxdownloader.shared.ui.widget.NotificationType
import com.syntaxdownloader.shared.ui.widget.sort.Sort
import com.syntaxdownloader.shared.ui.widget.table.customtable.TableState
import com.syntaxdownloader.desktop.utils.*
import com.syntaxdownloader.util.compose.action.MenuItem
import com.syntaxdownloader.util.compose.action.buildMenu
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.DpSize
import androidx.compose.ui.unit.dp
import com.syntaxdownloader.UpdateManager
import com.syntaxdownloader.shared.pages.adddownload.AddDownloadCredentialsInUiProps
import com.syntaxdownloader.desktop.pages.category.DesktopCategoryDialogManager
import com.syntaxdownloader.desktop.storage.AppSettingsStorage
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.shared.pagemanager.EditDownloadDialogManager
import com.syntaxdownloader.shared.pagemanager.EnterNewURLDialogManager
import com.syntaxdownloader.shared.pagemanager.FileChecksumDialogManager
import com.syntaxdownloader.shared.pagemanager.NotificationSender
import com.syntaxdownloader.shared.pagemanager.QueuePageManager
import com.syntaxdownloader.shared.pages.home.BaseHomeComponent
import com.syntaxdownloader.shared.util.*
import com.syntaxdownloader.shared.util.FileIconProvider
import com.syntaxdownloader.shared.util.category.CategoryManager
import com.syntaxdownloader.shared.util.category.DefaultCategories
import com.syntaxdownloader.shared.util.extractors.linkextractor.DefaultDownloadCredentialsExtractor
import com.arkivanov.decompose.ComponentContext
import com.syntaxdownloader.downloader.monitor.*
import com.syntaxdownloader.downloader.queue.QueueManager
import com.syntaxdownloader.util.flow.combineStateFlows
import com.syntaxdownloader.util.flow.mapTwoWayStateFlow
import com.syntaxdownloader.downloader.downloaditem.IDownloadCredentials
import com.syntaxdownloader.util.AppVersionTracker
import com.syntaxdownloader.util.compose.asStringSource
import com.syntaxdownloader.util.compose.asStringSourceWithARgs
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.*
import kotlinx.coroutines.launch
import org.koin.core.component.KoinComponent
import org.koin.core.component.inject
import java.io.File
import kotlin.collections.map
import kotlin.getValue
import kotlin.time.Duration.Companion.milliseconds
import kotlin.time.Duration.Companion.seconds


class HomeComponent(
    ctx: ComponentContext,
    downloadItemOpener: DownloadItemOpener,
    downloadDialogManager: DesktopDownloadDialogManager,
    editDownloadDialogManager: EditDownloadDialogManager,
    override val enterNewURLDialogManager: EnterNewURLDialogManager,
    desktopAddDownloadDialogManager: DesktopAddDownloadDialogManager,
    fileChecksumDialogManager: FileChecksumDialogManager,
    queuePageManager: QueuePageManager,
    categoryDialogManager: DesktopCategoryDialogManager,
    notificationSender: NotificationSender,
    downloadSystem: DownloadSystem,
    categoryManager: CategoryManager,
    queueManager: QueueManager,
    defaultCategories: DefaultCategories,
    fileIconProvider: FileIconProvider,
) : BaseHomeComponent(
    componentContext = ctx,
    downloadItemOpener = downloadItemOpener,
    downloadDialogManager = downloadDialogManager,
    editDownloadDialogManager = editDownloadDialogManager,
    addDownloadDialogManager = desktopAddDownloadDialogManager,
    fileChecksumDialogManager = fileChecksumDialogManager,
    queuePageManager = queuePageManager,
    categoryDialogManager = categoryDialogManager,
    notificationSender = notificationSender,
    downloadSystem = downloadSystem,
    categoryManager = categoryManager,
    queueManager = queueManager,
    defaultCategories = defaultCategories,
    fileIconProvider = fileIconProvider,
),
    ContainsShortcuts,
    KoinComponent {
    private val pageStorage: PageStatesStorage by inject()
    private val appSettings: AppSettingsStorage by inject()
    private val updateManager: UpdateManager by inject()
    private val appVersionTracker: AppVersionTracker by inject()
    val mergeTopBarWithTitleBar = appSettings.mergeTopBarWithTitleBar

    private val homePageStateToPersist = MutableStateFlow(pageStorage.homePageStorage.value)

    init {
        HomeComponent.homeComponentCreationCount++
    }

    private fun isFirstVisitInThisSession(): Boolean {
        return HomeComponent.homeComponentCreationCount == 1
    }

    init {
        homePageStateToPersist
            .debounce(500.milliseconds)
            .onEach { newValue ->
                pageStorage.homePageStorage.update { newValue }
            }.launchIn(scope)
    }

    init {
        if (!appSettings.browserIntegrationPrompted.value) {
            appSettings.browserIntegrationPrompted.value = true
            scope.launch {
                delay(1.seconds)
                openBrowserIntegrationPage()
            }
        }
    }

    private val _windowSize = homePageStateToPersist.mapTwoWayStateFlow(
        map = {
            it.windowSize.let { (x, y) ->
                DpSize(x.dp, y.dp)
            }
        },
        unMap = {
            copy(
                windowSize = it.width.value to it.height.value
            )
        }
    )
    val windowSize = _windowSize.asStateFlow()
    fun setWindowSize(dpSize: DpSize) {
        _windowSize.value = dpSize
    }

    private val _isMaximized = homePageStateToPersist.mapTwoWayStateFlow(
        map = {
            it.isMaximized
        },
        unMap = {
            copy(isMaximized = it)
        }
    )
    val isMaximized = _isMaximized.asStateFlow()
    fun setIsMaximized(value: Boolean) {
        _isMaximized.value = value
    }

    private val _categoriesWidth = homePageStateToPersist.mapTwoWayStateFlow(
        map = {
            it.categoriesWidth.dp.coerceIn(CATEGORIES_SIZE_RANGE)
        },
        unMap = {
            copy(categoriesWidth = it.coerceIn(CATEGORIES_SIZE_RANGE).value)
        }
    )
    val categoriesWidth = _categoriesWidth.asStateFlow()
    fun setCategoriesWidth(updater: (Dp) -> Dp) {
        _categoriesWidth.value = updater(_categoriesWidth.value)
    }

    private val mainItem = MutableStateFlow<Long?>(null)


    val menu: List<MenuItem.SubMenu> = buildMenu {
        subMenu(Res.string.file.asStringSource()) {
            +newDownloadAction
            +newDownloadFromClipboardAction
            +batchDownloadAction
            separator()
            +requestExitAction

        }
        subMenu(Res.string.tasks.asStringSource()) {
//            +toggleQueueAction
            +startQueueGroupAction
            +stopQueueGroupAction
            separator()
            +stopAllAction
            separator()
            subMenu(
                title = Res.string.delete.asStringSource(),
                icon = MyIcons.remove
            ) {
                item(Res.string.all_missing_files.asStringSource()) {
                    requestDelete(downloadSystem.getListOfDownloadThatMissingFileOrHaveNotProgress().map { it.id })
                }
                item(Res.string.all_finished.asStringSource()) {
                    requestDelete(downloadSystem.getFinishedDownloadIds())
                }
                item(Res.string.all_unfinished.asStringSource()) {
                    requestDelete(downloadSystem.getUnfinishedDownloadIds())
                }
                item(Res.string.entire_list.asStringSource()) {
                    requestDelete(downloadSystem.getAllDownloadIds())
                }
            }
        }
        subMenu(Res.string.tools.asStringSource()) {
            if (AppInfo.isInDebugMode()) {
                +dummyException
                +dummyMessage
                +shutdown
                separator()
            }
            +browserIntegrationAction
            separator()
            +perHostSettings
            +gotoSettingsAction
        }
        subMenu(Res.string.help.asStringSource()) {
            +checkForUpdateAction
            +openAboutAction
        }
    }.filterIsInstance<MenuItem.SubMenu>()


    private val shouldShowOptions = MutableStateFlow(false)
    val downloadOptions = combineStateFlows(
        shouldShowOptions,
        selectionList,
    ) { shouldShowOptions, selectionList ->
        if (!shouldShowOptions) {
            null
        } else {
            MenuItem.SubMenu(
                icon = null,
                title = if (selectionList.size == 1) {
                    (downloadActions.defaultItem.value?.name ?: "")
                        .asStringSource()
                } else {
                    Res.string.n_items_selected
                        .asStringSourceWithARgs(
                            Res.string.n_items_selected_createArgs(
                                count = selectionList.size.toString()
                            )
                        )
                },
                items = downloadActions.menu
            )
        }
    }

    val tableState = TableState(
        cells = DownloadListCells.allCells,
        initialVisibleItems = DownloadListCells.initiallyVisibleCells,
        forceVisibleCells = listOf(
            DownloadListCells.Name,
        ),
        initialSortBy = Sort(DownloadListCells.DateAdded, Sort.DEFAULT_IS_DESCENDING)
    ).apply {
        homePageStateToPersist.value.downloadListState?.let {
            load(it)
        }
        onPropChange.onEach {
            homePageStateToPersist.update {
                it.copy(downloadListState = save())
            }
        }.launchIn(scope)
    }


    fun onRequestOpenDownloadItemOption(
        mainItem: IDownloadItemState?,
    ) {
        if (mainItem != null && mainItem.id !in selectionList.value) {
            newSelection(listOf(mainItem.id))
        }
        this.mainItem.value = mainItem?.id
        shouldShowOptions.update { true }
    }

    fun onRequestCloseDownloadItemOption() {
        shouldShowOptions.update { false }
        mainItem.value = null
    }



    fun importLinks(links: List<AddDownloadCredentialsInUiProps>) {
        val size = links.size
        when {
            size <= 0 -> {
                return
            }

            size > 0 -> {
                requestAddNewDownload(links)
            }
        }
    }

    val currentActiveDrops: MutableStateFlow<List<IDownloadCredentials>?> = MutableStateFlow(null)


    private fun parseLinks(v: String): List<IDownloadCredentials> {
        return DefaultDownloadCredentialsExtractor.extract(v)
            .distinctBy { it.link }
    }

    fun onExternalTextDraggedIn(readText: () -> String) {
        val v = readText()
        val parsedLinks = parseLinks(v)
        currentActiveDrops.update { parsedLinks }
    }

    fun onExternalFilesDraggedIn(getFilePaths: () -> List<File>) {
        val filePaths = kotlin.runCatching { getFilePaths() }
            .getOrNull()?.filter { it.length() <= 1024 * 1024 } ?: return
        onExternalTextDraggedIn {
            filePaths
                .firstOrNull()
                ?.readText()
                .orEmpty()
        }
    }

    fun onDragExit() {
        currentActiveDrops.update { null }
    }

    fun onDropped() {
        currentActiveDrops.value?.let {
            importLinks(it.map {
                AddDownloadCredentialsInUiProps(credentials = it)
            })
        }
    }

    fun openFolder(id: Long) {
        scope.launch {
            downloadItemOpener.openDownloadItemFolder(id)
        }
    }

    fun bringToFront() {
        sendEffect(Effects.BringToFront)
    }

    init {
        if (isFirstVisitInThisSession()) {
            // if the app is updated then clean downloaded files
            if (appVersionTracker.isUpgraded()) {
                // clean update files
                scope.launch {
                    // temporary fix:
                    // at the moment we relly on DownloadMonitor for getting the list of downloads by their folder
                    // so wait for the download list to be updated by the download monitor
                    delay(1.seconds)
                    // then clean up the downloaded files
                    updateManager.cleanDownloadedFiles()
                }
                // show user about update
                scope.launch {
                    // let user focus to the app
                    delay(1.seconds)
                    notificationSender.sendNotification(
                        title = Res.string.update_updater.asStringSource(),
                        description = Res.string.update_app_updated_to_version_n.asStringSourceWithARgs(
                            Res.string.update_app_updated_to_version_n_createArgs(
                                version = appVersionTracker.currentVersion.toString()
                            )
                        ),
                        type = NotificationType.Success,
                        tag = "Updater"
                    )
                }
            }
        }
    }

    private val downloadActions = DesktopDownloadActions(
        scope = scope,
        downloadSystem = downloadSystem,
        downloadDialogManager = downloadDialogManager,
        editDownloadDialogManager = editDownloadDialogManager,
        fileChecksumDialogManager = fileChecksumDialogManager,
        selections = selectionListItems,
        mainItem = mainItem,
        queueManager = queueManager,
        categoryManager = categoryManager,
        openFile = this::openFile,
        openWith = this::openWith,
        openFolder = this::openFolder,
        requestDelete = this::requestDelete,
        requestShowQRCode = this::requestOpenQRCodeScreen,
    )

    override val shortcutManager = DesktopShortcutManager().apply {
        val metaKey = "ctrl"
        "DELETE" to downloadActions.deleteAction
        "$metaKey N" to newDownloadAction
        "$metaKey V" to newDownloadFromClipboardAction
        "$metaKey C" to downloadActions.copyDownloadLinkAction
        "$metaKey alt S" to gotoSettingsAction
        "$metaKey Q" to requestExitAction
        "$metaKey O" to downloadActions.openFileAction
        "$metaKey F" to downloadActions.openFolderAction
        "$metaKey E" to downloadActions.editDownloadAction
        "$metaKey P" to downloadActions.pauseAction
        "$metaKey R" to downloadActions.resumeAction
        "$metaKey I" to downloadActions.openDownloadDialogAction
    }
    val showLabels = appSettings.showIconLabels
    val headerActions = buildMenu {
        separator()
        +downloadActions.resumeAction
        +downloadActions.pauseAction
        separator()
        +startQueueGroupAction
        +stopQueueGroupAction
        +openQueuesAction
        separator()
        +stopAllAction
        separator()
        +downloadActions.deleteAction
        separator()
        +gotoSettingsAction
    }

    companion object {
        private var homeComponentCreationCount = 0
        val CATEGORIES_SIZE_RANGE = 0.dp..500.dp
    }
    sealed interface Effects : BaseHomeComponent.Effects.PlatformEffects {
        data object BringToFront : Effects
    }
}
