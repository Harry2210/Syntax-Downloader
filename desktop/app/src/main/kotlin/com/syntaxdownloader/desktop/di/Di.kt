package com.syntaxdownloader.desktop.di

import com.syntaxdownloader.github.GithubApi
import com.syntaxdownloader.UpdateDownloadLocationProvider
import com.syntaxdownloader.UpdateManager
import com.syntaxdownloader.desktop.DesktopAddDownloadDialogManager
import com.syntaxdownloader.desktop.AppArguments
import com.syntaxdownloader.integration.IntegrationHandler
import com.syntaxdownloader.desktop.AppComponent
import com.syntaxdownloader.desktop.DesktopDownloadDialogManager
import com.syntaxdownloader.shared.pagemanager.EditDownloadDialogManager
import com.syntaxdownloader.shared.pagemanager.FileChecksumDialogManager
import com.syntaxdownloader.shared.pagemanager.NotificationSender
import com.syntaxdownloader.shared.pagemanager.PerHostSettingsPageManager
import com.syntaxdownloader.shared.pagemanager.QueuePageManager
import com.syntaxdownloader.shared.util.SharedConstants
import com.syntaxdownloader.desktop.PowerActionManager
import com.syntaxdownloader.desktop.actions.onevennts.DesktopOnDownloadCompletionActionProvider
import com.syntaxdownloader.desktop.actions.onevennts.DesktopOnQueueEventActionProvider
import com.syntaxdownloader.desktop.integration.IntegrationHandlerImp
import com.syntaxdownloader.desktop.pages.category.DesktopCategoryDialogManager
import com.syntaxdownloader.desktop.pages.settings.FontManager
import com.syntaxdownloader.shared.ui.theme.ThemeManager
import com.syntaxdownloader.downloader.queue.QueueManager
import com.syntaxdownloader.desktop.repository.AppRepository
import com.syntaxdownloader.desktop.storage.*
import com.syntaxdownloader.shared.util.ui.icon.MyIcons
import com.syntaxdownloader.shared.util.ui.theme.ISystemThemeDetector
import com.syntaxdownloader.desktop.utils.*
import com.syntaxdownloader.desktop.nativemessaging.NativeMessaging
import com.syntaxdownloader.desktop.utils.proxy.AutoConfigurableProxyProviderForDesktop
import com.syntaxdownloader.desktop.utils.proxy.DesktopSystemProxySelectorProvider
import com.syntaxdownloader.desktop.utils.proxy.ProxyCachingConfig
import com.syntaxdownloader.desktop.utils.renderapi.CustomRenderApi
import com.syntaxdownloader.integration.model.HLSDownloadCredentialsFromIntegration
import com.syntaxdownloader.integration.model.HttpDownloadCredentialsFromIntegration
import com.syntaxdownloader.integration.model.IDownloadCredentialsFromIntegration
import com.syntaxdownloader.integration.model.YtDlpDownloadCredentialsFromIntegration
import com.arkivanov.decompose.DefaultComponentContext
import com.arkivanov.essenty.lifecycle.LifecycleRegistry
import com.syntaxdownloader.downloader.DownloadManagerMinimalControl
import com.syntaxdownloader.downloader.DownloadSettings
import com.syntaxdownloader.downloader.connection.HttpDownloaderClient
import com.syntaxdownloader.downloader.connection.OkHttpHttpDownloaderClient
import com.syntaxdownloader.downloader.db.*
import com.syntaxdownloader.downloader.monitor.DownloadMonitor
import com.syntaxdownloader.downloader.utils.IDiskStat
import com.syntaxdownloader.integration.Integration
import com.syntaxdownloader.resources.SDMLanguageResources
import com.syntaxdownloader.shared.IApplicationBackgroundTracker
import com.syntaxdownloader.shared.downloaderinui.DownloaderInUiRegistry
import com.syntaxdownloader.shared.downloaderinui.hls.HLSDownloaderInUi
import com.syntaxdownloader.shared.downloaderinui.http.HttpDownloaderInUi
import com.syntaxdownloader.shared.downloaderinui.ytdlp.YtDlpDownloaderInUi
import com.syntaxdownloader.shared.pagemanager.SettingsPageManager
import com.syntaxdownloader.shared.platformApplicationBackgroundTracker
import com.syntaxdownloader.shared.repository.BaseAppRepository
import com.syntaxdownloader.shared.storage.appsettings.BaseAppSettingsStorage
import com.syntaxdownloader.shared.storage.DnsSettings
import com.syntaxdownloader.shared.storage.ExtraDownloadSettingsStorage
import com.syntaxdownloader.shared.storage.ExtraQueueSettingsStorage
import com.syntaxdownloader.shared.storage.IDNSSettingsStorage
import com.syntaxdownloader.shared.storage.IExtraDownloadSettingsStorage
import com.syntaxdownloader.shared.storage.IExtraQueueSettingsStorage
import com.syntaxdownloader.shared.storage.ISelectQueueStorage
import com.syntaxdownloader.shared.storage.PerHostSettingsDatastoreStorage
import com.syntaxdownloader.shared.storage.ProxyDatastoreStorage
import com.syntaxdownloader.shared.storage.SelectQueueSettings
import com.syntaxdownloader.shared.storage.appsettings.DesktopSettingsSchema
import com.syntaxdownloader.shared.storage.impl.DNSStorage
import com.syntaxdownloader.shared.storage.impl.SelectQueueStorage
import com.syntaxdownloader.shared.ui.theme.ThemeSettingsStorage
import com.syntaxdownloader.shared.ui.widget.NotificationManager
import com.syntaxdownloader.shared.updater.UpdateDownloaderViaDownloadSystem
import com.syntaxdownloader.shared.util.AppVersion
import com.syntaxdownloader.shared.util.DefinedPaths
import com.syntaxdownloader.shared.util.DesktopDiskStat
import com.syntaxdownloader.shared.util.DesktopSystemThemeDetector
import com.syntaxdownloader.shared.util.SizeAndSpeedUnitProvider
import com.syntaxdownloader.shared.util.UserAgentProviderFromSettings
import com.syntaxdownloader.shared.util.*
import com.syntaxdownloader.updateapplier.DesktopDirectLinkUpdateApplier
import com.syntaxdownloader.updateapplier.UpdateApplier
import com.syntaxdownloader.downloader.DownloadManager
import kotlinx.coroutines.*
import kotlinx.serialization.json.Json
import okhttp3.Dispatcher
import okhttp3.OkHttpClient
import org.koin.core.component.KoinComponent
import org.koin.core.context.startKoin
import org.koin.dsl.bind
import org.koin.dsl.module
import com.syntaxdownloader.updatechecker.GithubUpdateChecker
import com.syntaxdownloader.updatechecker.UpdateChecker
import com.syntaxdownloader.util.AppVersionTracker
import com.syntaxdownloader.shared.util.appinfo.PreviousVersion
import com.syntaxdownloader.shared.util.autoremove.RemovedDownloadsFromDiskTracker
import com.syntaxdownloader.shared.util.category.*
import com.syntaxdownloader.shared.util.di.BaseOKHttpClientQualifier
import com.syntaxdownloader.shared.util.dns.AppDns
import com.syntaxdownloader.shared.util.dns.DnsOptionProvider
import com.syntaxdownloader.shared.util.downloaderror.DownloadErrorMapperRegistryFactory
import com.syntaxdownloader.shared.util.downloaderror.faileddownloads.FailedDownloadErrorStorageInMemory
import com.syntaxdownloader.shared.util.downloaderror.faileddownloads.FailedDownloads
import com.syntaxdownloader.shared.util.downloaderror.faileddownloads.IFailedDownloadErrorStorage
import com.syntaxdownloader.shared.util.keepawake.KeepAwakeManager
import com.syntaxdownloader.shared.util.keepawake.platformKeepAwake
import com.syntaxdownloader.shared.util.notification.INotificationSettingsStorage
import com.syntaxdownloader.shared.util.ondownloadcompletion.OnDownloadCompletionActionProvider
import com.syntaxdownloader.shared.util.ondownloadcompletion.OnDownloadCompletionActionRunner
import com.syntaxdownloader.shared.util.onqueuecompletion.OnQueueEventActionRunner
import com.syntaxdownloader.shared.util.onqueuecompletion.OnQueueCompletionActionProvider
import com.syntaxdownloader.shared.util.perhostsettings.IPerHostSettingsStorage
import com.syntaxdownloader.shared.util.perhostsettings.PerHostSettingsItem
import com.syntaxdownloader.shared.util.perhostsettings.PerHostSettingsManager
import com.syntaxdownloader.shared.util.ui.IMyIcons
import com.syntaxdownloader.shared.util.proxy.IProxyStorage
import com.syntaxdownloader.shared.util.proxy.ProxyData
import com.syntaxdownloader.shared.util.proxy.ProxyManager
import com.syntaxdownloader.shared.util.systemusage.SystemUsageMonitor
import com.syntaxdownloader.shared.util.systemusage.platformSystemUsageMonitor
import com.arkivanov.essenty.lifecycle.Lifecycle
import com.syntaxdownloader.downloader.DownloaderRegistry
import com.syntaxdownloader.downloader.connection.UserAgentProvider
import com.syntaxdownloader.downloader.connection.proxy.AutoConfigurableProxyProvider
import com.syntaxdownloader.downloader.connection.proxy.ProxyStrategyProvider
import com.syntaxdownloader.downloader.connection.proxy.SystemProxySelectorProvider
import com.syntaxdownloader.downloader.downloaditem.DownloadJob
import com.syntaxdownloader.downloader.downloaditem.IDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.IDownloadItem
import com.syntaxdownloader.downloader.downloaditem.hls.HLSDownloader
import com.syntaxdownloader.downloader.downloaditem.http.HttpDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.http.HttpDownloadItem
import com.syntaxdownloader.downloader.downloaditem.http.HttpDownloader
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloader
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpToolsManager
import java.io.File
import com.syntaxdownloader.downloader.monitor.DownloadItemStateFactory
import com.syntaxdownloader.downloader.monitor.IDownloadMonitor
import com.syntaxdownloader.downloader.queue.ManualDownloadQueue
import com.syntaxdownloader.downloader.utils.EmptyFileCreator
import com.syntaxdownloader.util.compose.IIconResolver
import com.syntaxdownloader.util.compose.localizationmanager.LanguageManager
import com.syntaxdownloader.util.compose.localizationmanager.LanguageSourceProvider
import com.syntaxdownloader.util.compose.localizationmanager.LanguageStorage
import com.syntaxdownloader.util.config.datastore.createSchemaBasedDatastore
import com.syntaxdownloader.util.config.datastore.kotlinxSerializationDataStore
import com.syntaxdownloader.util.startup.AbstractStartupManager
import com.syntaxdownloader.util.startup.Startup
import kotlinx.serialization.modules.SerializersModule
import kotlinx.serialization.modules.polymorphic
import okhttp3.Protocol
import okhttp3.internal.tls.OkHostnameVerifier

val downloaderModule = module {
    single<IDownloadQueueDatabase> {
        val definedPaths = get<DefinedPaths>()

        DownloadQueueFileStorageDatabase(
            queueFolder = get<DownloadFoldersRegistry>().registerAndGet(
                definedPaths.queuesDir
            ),
            fileSaver = get(),
        )
    }
    single<IDownloadListDb> {
        val definedPaths = get<DefinedPaths>()
        DownloadListFileStorage(
            downloadListFolder = get<DownloadFoldersRegistry>().registerAndGet(
                definedPaths.downloadListDir
            ),
            fileSaver = get(),
        )
    }
    single {
        TransactionalFileSaver(get())
    }
    single<IDownloadPartListDb> {
        val definedPaths = get<DefinedPaths>()
        PartListFileStorage(
            get<DownloadFoldersRegistry>().registerAndGet(
                definedPaths.partsDir
            ),
            get()
        )
    }
    single<IDiskStat> {
        DesktopDiskStat()
    }
    single<ISystemThemeDetector> {
        DesktopSystemThemeDetector()
    }
    single {
        QueueManager(get(), get())
    }
    single {
        DownloadFoldersRegistry()
    }
    single {
        DownloadSettings(
            8,
        )
    }
    single {
        ProxyManager(
            get()
        )
    }.bind<ProxyStrategyProvider>()
    single {
        ProxyCachingConfig.default()
    }
    single<AutoConfigurableProxyProvider> {
        AutoConfigurableProxyProviderForDesktop(get())
    }
    single<SystemProxySelectorProvider> {
        DesktopSystemProxySelectorProvider(get())
    }
    single<UserAgentProvider> {
        UserAgentProviderFromSettings(get())
    }
    single<HttpDownloaderClient> {
        OkHttpHttpDownloaderClient(
            get(),
            get(),
            get(),
            get(),
            get(),
        )
    }
    single {
        val downloadSettings: DownloadSettings = get()
        EmptyFileCreator(
            diskStat = get(),
            useSparseFile = { downloadSettings.useSparseFileAllocation }
        )
    }
    single {
        val definedPaths = get<DefinedPaths>()
        YtDlpToolsManager(
            toolsDir = definedPaths.systemDir.resolve("tools").toFile(),
            okHttpClient = get(),
            extraSearchDirs = listOfNotNull(AppInfo.installationFolder?.let(::File)),
        )
    }
    single {
        YtDlpDownloader(inject())
    }
    single {
        YtDlpDownloaderInUi(get(), get())
    }
    single {
        HLSDownloader(inject())
    }
    single {
        HLSDownloaderInUi(get(), get())
    }
    single {
        HttpDownloader(inject())
    }
    single {
        HttpDownloaderInUi(get(), get())
    }
    single {
        DownloaderInUiRegistry().apply {
            add(get<YtDlpDownloaderInUi>())
            add(get<HttpDownloaderInUi>())
            add(get<HLSDownloaderInUi>())
        }
    }.bind<DownloadItemStateFactory<IDownloadItem, DownloadJob>>()
    single {
        DownloaderRegistry().apply {
            add(get<YtDlpDownloader>())
            add(get<HttpDownloader>())
            add(get<HLSDownloader>())
        }
    }
    single {
        val definedPaths = get<DefinedPaths>()
        DownloadManager(
            get(),
            get(),
            get(),
            get(),
            get(),
            get<DownloadFoldersRegistry>().registerAndGet(
                definedPaths.downloadDataDir
            )
        )
    }.bind(DownloadManagerMinimalControl::class)
    single {
        ManualDownloadQueue(get(), get())
    }
    single<IDownloadMonitor> {
        DownloadMonitor(
            downloadManager = get(),
            manualDownloadQueue = get(),
            downloadItemStateFactory = inject(),
        )
    }
}
val downloadSystemModule = module {
    single {
        val definedPaths = get<DefinedPaths>()
        get<DownloadFoldersRegistry>().registerAndGet(definedPaths.categoriesDir)
        CategoryFileStorage(
            file = definedPaths.categoriesFile.toFile(),
            fileSaver = get()
        )
    }.bind<CategoryStorage>()
    single {
        FileIconProviderUsingCategoryIcons(
            get(),
            get(),
            get(),
            get(),
        )
    }.bind<FileIconProvider>()
    single {
        DefaultCategories(
            icons = get(),
            getDefaultDownloadFolder = {
                get<AppSettingsStorage>().defaultDownloadFolder.value
            }
        )
    }
    single {
        DownloadManagerCategoryItemProvider(get())
    }.bind<ICategoryItemProvider>()
    single {
        CategoryManager(
            categoryStorage = get(),
            scope = get(),
            defaultCategoriesFactory = get(),
            categoryItemProvider = get(),
        )
    }

    single {
        DownloadSystem(
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
        )
    }
    single {
        val definedPaths = get<DefinedPaths>()
        val extraDownloadSettingsStorageFolder = get<DownloadFoldersRegistry>().registerAndGet(
            definedPaths.extraDownloadSettings
        )
        ExtraDownloadSettingsStorage(
            extraDownloadSettingsStorageFolder,
            get(),
            DesktopExtraDownloadItemSettings
        )
    }.bind<IExtraDownloadSettingsStorage<*>>()
    single {
        val definedPaths = get<DefinedPaths>()
        val extraQueueSettingsStorageFolder = get<DownloadFoldersRegistry>().registerAndGet(
            definedPaths.extraQueueSettings
        )
        ExtraQueueSettingsStorage(
            extraQueueSettingsStorageFolder,
            get(),
            DesktopExtraQueueSettings
        )
    }.apply {
        bind<IExtraQueueSettingsStorage<*>>()
    }
    single<OnDownloadCompletionActionProvider> {
        DesktopOnDownloadCompletionActionProvider(get())
    }
    single<OnQueueCompletionActionProvider> {
        DesktopOnQueueEventActionProvider(get())
    }
    single {
        OnDownloadCompletionActionRunner(
            downloadManagerMinimalControl = get(),
            scope = get(),
            onDownloadCompletionActionProvider = get(),
        )
    }
    single {
        OnQueueEventActionRunner(
            queueManager = get(),
            scope = get(),
            onQueueCompletionActionProvider = get(),
        )
    }
}
val coroutineModule = module {
    single {
        CoroutineScope(SupervisorJob())
    }
}
val jsonModule = module {
    single {
        val downloaderRegistry: DownloaderRegistry by inject()
        Json {
            this.encodeDefaults = true
            this.prettyPrint = true
            this.ignoreUnknownKeys = true
            this.serializersModule = SerializersModule {
                polymorphic(IDownloadItem::class) {
                    downloaderRegistry.getAll().forEach {
                        subclass(it.downloadItemClass, it.downloadItemSerializer)
                    }
                    defaultDeserializer {
                        HttpDownloadItem.serializer()
                    }
                }
                polymorphic(IDownloadCredentials::class) {
                    downloaderRegistry.getAll().forEach {
                        subclass(it.downloadCredentialsClass, it.downloadCredentialsSerializer)
                    }
                    defaultDeserializer {
                        HttpDownloadCredentials.serializer()
                    }
                }
                // TODO remove this later
                polymorphic(IDownloadCredentialsFromIntegration::class) {
                    subclass(
                        HttpDownloadCredentialsFromIntegration::class,
                        HttpDownloadCredentialsFromIntegration.serializer()
                    )
                    subclass(
                        HLSDownloadCredentialsFromIntegration::class,
                        HLSDownloadCredentialsFromIntegration.serializer()
                    )
                    subclass(
                        YtDlpDownloadCredentialsFromIntegration::class,
                        YtDlpDownloadCredentialsFromIntegration.serializer()
                    )
                    defaultDeserializer {
                        HttpDownloadCredentialsFromIntegration.serializer()
                    }
                }
            }
        }
    }
}
val integrationModule = module {
    single<IntegrationHandler> {
        IntegrationHandlerImp()
    }
    single {
        Integration(get(), get(), get(), AppInfo.isInDebugMode())
    }
}
val updaterModule = module {
    single {
        val definedPaths = get<DefinedPaths>()
        UpdateDownloadLocationProvider {
            definedPaths.updateDownloadLocation.toFile()
        }
    }
    single<UpdateApplier> {
        val definedPaths = get<DefinedPaths>()
        definedPaths.updateDownloadLocation
        DesktopDirectLinkUpdateApplier(
            installationFolder = AppInfo.installationFolder,
            updateFolder = definedPaths.updateDir.toString(),
            logDir = definedPaths.logDir.toString(),
            appName = AppInfo.name,
            updatePreparer = UpdateDownloaderViaDownloadSystem(
                get(),
                get(),
            ),
        )
    }
    single<UpdateChecker> {
        GithubUpdateChecker(
            AppVersion.get(),
            githubApi = GithubApi(
                gistId = SharedConstants.updateGistId,
                client = OkHttpClient
                    .Builder()
                    .build()
            )
        )
    }
    single {
        UpdateManager(
            updateChecker = get(),
            updateApplier = get(),
            appVersionTracker = get(),
        )
    }
}
val startUpModule = module {
    single {
        Startup.getStartUpManagerForDesktop(
            name = AppInfo.displayName,
            path = AppInfo.mainExeFile,
            args = listOf(AppArguments.Args.BACKGROUND),
            packageName = AppInfo.packageName,
        )
    }.apply {
        bind<AbstractStartupManager>()
    }
}
val nativeMessagingModule = module {
    single<NativeMessaging> {
        NativeMessaging.getDefault(get())
    }
}

val appModule = module {
    includes(downloaderModule)
    includes(downloadSystemModule)
    includes(coroutineModule)
    includes(jsonModule)
    includes(integrationModule)
    includes(updaterModule)
    includes(startUpModule)
    includes(nativeMessagingModule)
//    single {
//        NetworkChecker(get())
//    }
    single {
        AppInfo.definedPaths
    }.bind<DefinedPaths>()
    single {
        AppRepository(
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
            get(),
        )
    }.apply {
        bind<BaseAppRepository>()
        bind<SizeAndSpeedUnitProvider>()
    }
    single {
        ThemeManager(get(), get(), get())
    }
    single {
        FontManager(get())
    }
    single {
        LanguageManager(
            get(),
            LanguageSourceProvider(
                SDMLanguageResources.defaultLanguageResource,
                SDMLanguageResources.languages,
            )
        )
    }
    single {
        MyIcons
    }.apply {
        bind<IMyIcons>()
        bind<IIconResolver>()
    }
    single {
        val definedPaths = get<DefinedPaths>()
        ProxyDatastoreStorage(
            kotlinxSerializationDataStore(
                definedPaths.proxySettingsFile.toFile(),
                get(),
                ProxyData::default,
            )
        )
    }.bind<IProxyStorage>()
    single {
        val definedPaths = get<DefinedPaths>()
        AppSettingsStorage(
            createSchemaBasedDatastore(
                definedPaths.appSettingsFile.toFile(),
                get(),
                DesktopSettingsSchema,
            )
        )
    }.apply {
        bind<BaseAppSettingsStorage>()
        bind<LanguageStorage>()
        bind<ThemeSettingsStorage>()
        bind<INotificationSettingsStorage>()
    }
    single {
        val definedPaths = get<DesktopDefinedPaths>()
        PageStatesStorage(
            kotlinxSerializationDataStore(
                definedPaths.pageStatesStorageFile.toFile(),
                get(),
                PageStatesModel::default,
            )
        )
    }
    single {
        val lifecycle = LifecycleRegistry(
            Lifecycle.State.RESUMED
        )
        val context = DefaultComponentContext(lifecycle)
        runBlocking {
            withContext(Dispatchers.Main) {
                AppComponent(context)
            }
        }
    }.apply {
        bind<DesktopDownloadDialogManager>()
        bind<DesktopAddDownloadDialogManager>()
        bind<DesktopCategoryDialogManager>()
        bind<EditDownloadDialogManager>()
        bind<FileChecksumDialogManager>()
        bind<QueuePageManager>()
        bind<NotificationSender>()
        bind<DownloadItemOpener>()
        bind<PerHostSettingsPageManager>()
        bind<PowerActionManager>()
        bind<SettingsPageManager>()
    }
    single {
        RemovedDownloadsFromDiskTracker(
            get(), get(), get(),
        )
    }
    single {
        val definedPaths = get<DefinedPaths>()
        PreviousVersion(
            systemPath = definedPaths.systemDir.toFile(),
            currentVersion = AppInfo.version,
        )
    }
    single {
        AppVersionTracker(
            previousVersion = {
                // it MUST be booted first
                get<PreviousVersion>().get()
            },
            currentVersion = AppInfo.version,
        )
    }

    single {
        val appSettingsStorage: AppSettingsStorage = get()
        AppSSLFactoryProvider(
            ignoreSSLCertificates = appSettingsStorage.ignoreSSLCertificates
        )
    }
    single {
        val appSettingsStorage: AppSettingsStorage = get()
        AppHostNameVerifier(
            delegateHostnameVerifier = OkHostnameVerifier,
            ignoreHostNameVerification = appSettingsStorage.ignoreSSLCertificates
        )
    }
    single {
        val definedPaths = get<DefinedPaths>()
        DNSStorage(
            kotlinxSerializationDataStore(
                definedPaths.dnsSettingsFile.toFile(),
                get(),
                ::DnsSettings
            )
        )
    }.apply {
        bind<IDNSSettingsStorage>()
        bind<DnsOptionProvider>()
    }
    single<OkHttpClient>(BaseOKHttpClientQualifier) {
        val appSSLFactoryProvider: AppSSLFactoryProvider = get()
        val appHostNameVerifier: AppHostNameVerifier = get()
        OkHttpClient
            .Builder()
            .dispatcher(Dispatcher().apply {
                //bypass limit on concurrent connections!
                maxRequests = Int.MAX_VALUE
                maxRequestsPerHost = Int.MAX_VALUE
            })
            .sslSocketFactory(
                appSSLFactoryProvider.createSSLSocketFactory(),
                appSSLFactoryProvider.trustManager,
            )
            .hostnameVerifier(appHostNameVerifier)
            .build()
    }
    single<AppDns> {
        AppDns(get<OkHttpClient>(BaseOKHttpClientQualifier), get())
    }
    single<OkHttpClient> {
        val baseClient = get<OkHttpClient>(BaseOKHttpClientQualifier)
        val appDns: AppDns = get()
        baseClient.newBuilder()
            .protocols(listOf(Protocol.HTTP_1_1))
            .dns(appDns)
            .build()
    }
    single {
        KeepAwakeManager(
            platformKeepAwake(),
            get(),
            get(),
        )
    }
    single<SystemUsageMonitor> {
        platformSystemUsageMonitor()
    }
    single<IApplicationBackgroundTracker> {
        platformApplicationBackgroundTracker()
    }
    single<IPerHostSettingsStorage> {
        val definedPaths = get<DefinedPaths>()
        PerHostSettingsDatastoreStorage(
            kotlinxSerializationDataStore<List<PerHostSettingsItem>>(
                definedPaths.perHostSettingsFile.toFile(),
                get(),
                ::emptyList,
            )
        )
    }
    single {
        DownloadErrorMapperRegistryFactory().createRegistry()
    }
    single<IFailedDownloadErrorStorage> {
        FailedDownloadErrorStorageInMemory()
    }
    single {
        FailedDownloads(
            get(),
            get(),
            get(),
            get(),
        )
    }
    single<ISelectQueueStorage> {
        val definedPaths = get<DesktopDefinedPaths>()
        SelectQueueStorage(
            kotlinxSerializationDataStore<SelectQueueSettings>(
                definedPaths.selectQueueSettingsFile.toFile(),
                get(),
                ::SelectQueueSettings,
            )
        )
    }
    single {
        PerHostSettingsManager(get())
    }
    single { NotificationManager() }

    single {
        val definedPaths = get<DesktopDefinedPaths>()
        CustomRenderApi(definedPaths.renderApiFile)
    }
}


object Di : KoinComponent {
    fun boot() {
        startKoin {
            modules(appModule)
        }
    }
}
