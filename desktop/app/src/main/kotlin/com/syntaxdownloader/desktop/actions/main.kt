package com.syntaxdownloader.desktop.actions

import com.syntaxdownloader.desktop.AppComponent
import com.syntaxdownloader.shared.util.SharedConstants
import com.syntaxdownloader.shared.util.BrowserType
import com.syntaxdownloader.desktop.di.Di
import com.syntaxdownloader.shared.util.ui.icon.MyIcons
import com.syntaxdownloader.desktop.utils.AppInfo
import com.syntaxdownloader.util.compose.action.simpleAction
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.shared.action.createCheckForUpdateAction
import com.syntaxdownloader.shared.action.createDownloadFromClipboardAction
import com.syntaxdownloader.shared.action.createNewDownloadAction
import com.syntaxdownloader.shared.action.createNewQueueAction
import com.syntaxdownloader.shared.action.createOpenAboutPage
import com.syntaxdownloader.shared.action.createOpenBatchDownloadAction
import com.syntaxdownloader.shared.action.createOpenOpenSourceThirdPartyLibrariesPage
import com.syntaxdownloader.shared.action.createOpenQueuesAction
import com.syntaxdownloader.shared.action.createOpenSettingsAction
import com.syntaxdownloader.shared.action.createOpenTranslatorsPageAction
import com.syntaxdownloader.shared.action.createPerHostSettingsPage
import com.syntaxdownloader.shared.action.createRequestExitAction
import com.syntaxdownloader.shared.action.createSpeedLimitGroupAction
import com.syntaxdownloader.shared.action.createStartQueueGroupAction
import com.syntaxdownloader.shared.action.createStopQueueGroupAction
import com.syntaxdownloader.downloader.queue.activeQueuesFlow
import com.syntaxdownloader.util.URLOpener
import com.syntaxdownloader.util.compose.asStringSource
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.flow.*
import org.koin.core.component.get

private val appComponent = Di.get<AppComponent>()
private val scope = Di.get<CoroutineScope>()
private val downloadSystem = appComponent.downloadSystem

private val activeQueuesFlow = downloadSystem
    .queueManager
    .activeQueuesFlow()
    .stateIn(
        scope,
        SharingStarted.WhileSubscribed(),
        emptyList()
    )

// desktop
val stopAllAction = createDesktopStopAllAction(scope, downloadSystem, appComponent, activeQueuesFlow)
val newDownloadAction = createNewDownloadAction(appComponent)
val newDownloadFromClipboardAction = createDownloadFromClipboardAction(appComponent)
val showDownloadList = simpleAction(
    Res.string.show_downloads.asStringSource(),
    MyIcons.download,
) {
    appComponent.openHome()
}
fun openBrowserIntegrationPage() {
    val edgeIntegrationUrl = SharedConstants.browserIntegrations
        .first { it.type == BrowserType.Edge }
        .url
    URLOpener.openUrl(edgeIntegrationUrl)
}

val browserIntegrationAction = simpleAction(
    title = Res.string.download_browser_integration.asStringSource(),
    icon = MyIcons.download,
) {
    openBrowserIntegrationPage()
}


// commonUsage but with desktop implementations
val newQueueAction = createNewQueueAction(scope, appComponent)
val openQueuesAction = createOpenQueuesAction(appComponent)
val openTranslators = createOpenTranslatorsPageAction(appComponent)
val openAboutAction = createOpenAboutPage(appComponent)
val checkForUpdateAction = createCheckForUpdateAction(appComponent.updater)
val gotoSettingsAction = createOpenSettingsAction(appComponent)
val useSpeedLimiterAction = createSpeedLimitGroupAction(appComponent.appRepository)
val perHostSettings = createPerHostSettingsPage(appComponent)
val requestExitAction = createRequestExitAction(scope, appComponent)
val startQueueGroupAction = createStartQueueGroupAction(scope, appComponent.downloadSystem.queueManager)
val stopQueueGroupAction = createStopQueueGroupAction(scope, activeQueuesFlow)
val batchDownloadAction = createOpenBatchDownloadAction(appComponent)
val openOpenSourceThirdPartyLibraries = createOpenOpenSourceThirdPartyLibrariesPage(appComponent)
