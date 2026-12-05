package com.syntaxdownloader.desktop.ui

import androidx.compose.runtime.*
import androidx.compose.ui.window.application
import com.syntaxdownloader.desktop.AppArguments
import com.syntaxdownloader.desktop.AppComponent
import com.syntaxdownloader.desktop.AppEffects
import com.syntaxdownloader.desktop.actions.gotoSettingsAction
import com.syntaxdownloader.desktop.actions.newDownloadFromClipboardAction
import com.syntaxdownloader.desktop.actions.requestExitAction
import com.syntaxdownloader.desktop.actions.showDownloadList
import com.syntaxdownloader.desktop.actions.startQueueGroupAction
import com.syntaxdownloader.desktop.actions.stopAllAction
import com.syntaxdownloader.desktop.actions.stopQueueGroupAction
import com.syntaxdownloader.desktop.actions.useSpeedLimiterAction
import com.syntaxdownloader.desktop.pages.about.ShowAboutDialog
import com.syntaxdownloader.desktop.pages.addDownload.ShowAddDownloadDialogs
import com.syntaxdownloader.desktop.pages.batchdownload.BatchDownloadWindow
import com.syntaxdownloader.desktop.pages.category.ShowCategoryDialogs
import com.syntaxdownloader.desktop.pages.checksum.FileChecksumWindow
import com.syntaxdownloader.desktop.pages.confirmexit.ConfirmExit
import com.syntaxdownloader.desktop.pages.credits.translators.ShowTranslators
import com.syntaxdownloader.desktop.pages.downloaderror.DownloadErrorDialog
import com.syntaxdownloader.desktop.pages.editdownload.EditDownloadWindow
import com.syntaxdownloader.desktop.pages.enterurl.EnterNewDownloadWindow
import com.syntaxdownloader.desktop.pages.extenallibs.ShowOpenSourceLibraries
import com.syntaxdownloader.desktop.pages.home.HomeWindow
import com.syntaxdownloader.desktop.pages.newQueue.NewQueueDialog
import com.syntaxdownloader.desktop.pages.perhostsettings.PerHostSettingsWindow
import com.syntaxdownloader.desktop.pages.poweractionalert.PowerActionAlert
import com.syntaxdownloader.desktop.pages.queue.QueuesWindow
import com.syntaxdownloader.desktop.pages.settings.FontManager
import com.syntaxdownloader.desktop.pages.settings.SettingWindow
import com.syntaxdownloader.desktop.pages.singleDownloadPage.ShowDownloadDialogs
import com.syntaxdownloader.desktop.pages.updater.ShowUpdaterDialog
import com.syntaxdownloader.desktop.ui.configurable.comon.CommonConfigurableRenderersForDesktop
import com.syntaxdownloader.desktop.ui.configurable.platform.PlatformConfigurableRenderersForDesktop
import com.syntaxdownloader.desktop.ui.widget.ShowMessageDialogs
import com.syntaxdownloader.desktop.ui.widget.Tray
import com.syntaxdownloader.desktop.utils.AppInfo
import com.syntaxdownloader.desktop.utils.GlobalAppExceptionHandler
import com.syntaxdownloader.desktop.utils.ProvideGlobalExceptionHandler
import com.syntaxdownloader.desktop.utils.isInDebugMode
import com.syntaxdownloader.shared.ui.ProvideCommonSettings
import com.syntaxdownloader.shared.ui.ProvideSizeUnits
import com.syntaxdownloader.shared.ui.configurable.ConfigurableRendererRegistry
import com.syntaxdownloader.shared.ui.theme.ABDownloaderTheme
import com.syntaxdownloader.shared.ui.theme.ThemeManager
import com.syntaxdownloader.shared.ui.widget.NotificationManager
import com.syntaxdownloader.shared.ui.widget.ProvideLanguageManager
import com.syntaxdownloader.shared.ui.widget.ProvideNotificationManager
import com.syntaxdownloader.shared.ui.widget.useNotification
import com.syntaxdownloader.shared.util.mvi.HandleEffects
import com.syntaxdownloader.shared.util.ui.ProvideDebugInfo
import com.syntaxdownloader.shared.util.ui.icon.MyIcons
import com.syntaxdownloader.util.compose.action.buildMenu
import com.syntaxdownloader.util.compose.localizationmanager.LanguageManager
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.launch
import kotlinx.coroutines.withTimeout
import org.koin.core.component.KoinComponent
import org.koin.core.component.get
import org.koin.core.component.inject
import kotlin.time.Duration.Companion.seconds

object Ui : KoinComponent {
    val scope: CoroutineScope by inject()
    val appComponent: AppComponent = get()
    val themeManager: ThemeManager = get()
    val fontManager: FontManager = get()
    val languageManager: LanguageManager = get()
    val notificationManager: NotificationManager = get()
    fun boot(
        appArguments: AppArguments,
    ) {
        themeManager.boot()
        fontManager.boot()
        languageManager.boot()
        appComponent.updater.requestCheckForUpdate(silent = true)
        if (!appArguments.startSilent) {
            appComponent.openHome()
        }
    }

    fun start(
        globalAppExceptionHandler: GlobalAppExceptionHandler,
    ) {
        application {
            ProvideLocalProviders(
                languageManager = languageManager,
                appComponent = appComponent,
                themeManager = themeManager,
                fontManager = fontManager,
                globalAppExceptionHandler = globalAppExceptionHandler,
                notificationManager = notificationManager,
            ) {
                HandleEffectsForApp(appComponent)
                SystemTray(appComponent)

                HomeWindow(appComponent)
                SettingWindow(appComponent)
                QueuesWindow(appComponent)
                BatchDownloadWindow(appComponent)
                EditDownloadWindow(appComponent)
                EnterNewDownloadWindow(appComponent)
                ShowAddDownloadDialogs(appComponent)
                ShowDownloadDialogs(appComponent)
                ShowCategoryDialogs(appComponent)
                FileChecksumWindow(appComponent)
                ShowUpdaterDialog(appComponent.updater)
                ShowAboutDialog(appComponent)
                NewQueueDialog(appComponent)
                ShowMessageDialogs(appComponent)
                ShowOpenSourceLibraries(appComponent)
                ShowTranslators(appComponent)
                ConfirmExit(appComponent)
                PowerActionAlert(appComponent)
                PerHostSettingsWindow(appComponent)
                DownloadErrorDialog(appComponent)
            }
        }
    }
}

@Composable
private fun ProvideLocalProviders(
    languageManager: LanguageManager,
    themeManager: ThemeManager,
    fontManager: FontManager,
    appComponent: AppComponent,
    notificationManager: NotificationManager,
    globalAppExceptionHandler: GlobalAppExceptionHandler,
    content: @Composable () -> Unit
) {
    val theme by themeManager.currentThemeColor.collectAsState()
    val fontFamily by fontManager.currentFontFamily.collectAsState()
    val configurableRendererRegistry = remember {
        ConfigurableRendererRegistry {
            listOf(
                PlatformConfigurableRenderersForDesktop,
                CommonConfigurableRenderersForDesktop,
            ).forEach {
                it.getAllRenderers().forEach { (key, renderer) ->
                    this.register(key, renderer)
                }
            }
        }
    }
    ProvideDebugInfo(AppInfo.isInDebugMode()) {
        ProvideLanguageManager(languageManager) {
            ProvideCommonSettings(
                appSettings = appComponent.appSettings,
                configurableRendererRegistry = configurableRendererRegistry,
                iconProvider = appComponent.iconFromUriResolver
            ) {
                ProvideNotificationManager(notificationManager) {
                    ABDownloaderTheme(
                        myColors = theme,
                        fontFamily = fontFamily,
                        uiScale = appComponent.uiScale.collectAsState().value
                    ) {
                        ProvideGlobalExceptionHandler(globalAppExceptionHandler) {
                            ProvideSizeUnits(appComponent.appRepository) {
                                content()
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun HandleEffectsForApp(appComponent: AppComponent) {
    val notificationManager = useNotification()
    val scope = rememberCoroutineScope()
    HandleEffects(appComponent) {
        when (it) {
            is AppEffects.SimpleNotificationNotification -> {
                scope.launch {
                    withTimeout(5.seconds) {
                        notificationManager.showNotification(it.notificationModel)
                    }
                }
            }
        }
    }
}

@Composable
private fun SystemTray(
    component: AppComponent,
) {
    val useSystemTray by component.useSystemTray.collectAsState()
    if (useSystemTray) {
        val menu = remember {
            buildMenu {
                +showDownloadList
                separator()
                +newDownloadFromClipboardAction
                separator()
                +startQueueGroupAction
                +stopQueueGroupAction
                +stopAllAction
                separator()
                +useSpeedLimiterAction
                +gotoSettingsAction
                separator()
                +requestExitAction
            }
        }
        Tray(
            icon = MyIcons.appIcon,
            tooltip = AppInfo.displayName,
            primaryAction = { showDownloadList.onClick() },
            menu = menu,
        )
    } else {
    }
}
