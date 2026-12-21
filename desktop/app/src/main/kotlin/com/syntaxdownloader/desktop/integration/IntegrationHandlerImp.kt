package com.syntaxdownloader.desktop.integration

import com.syntaxdownloader.desktop.AppComponent
import com.syntaxdownloader.desktop.repository.AppRepository
import com.syntaxdownloader.integration.IntegrationHandler
import com.syntaxdownloader.integration.model.*
import com.syntaxdownloader.shared.downloaderinui.BasicDownloadItem
import com.syntaxdownloader.shared.downloaderinui.DownloaderInUiRegistry
import com.syntaxdownloader.shared.pages.adddownload.AddDownloadCredentialsInUiProps
import com.syntaxdownloader.shared.pages.adddownload.ImportOptions
import com.syntaxdownloader.shared.pages.adddownload.SilentImportOptions
import com.syntaxdownloader.shared.util.DownloadSystem
import com.syntaxdownloader.downloader.NewDownloadItemProps
import com.syntaxdownloader.downloader.downloaditem.EmptyContext
import com.syntaxdownloader.downloader.downloaditem.hls.HLSDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.http.HttpDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadCredentials
import com.syntaxdownloader.downloader.queue.QueueManager
import com.syntaxdownloader.downloader.utils.OnDuplicateStrategy
import org.koin.core.component.KoinComponent
import org.koin.core.component.inject

class IntegrationHandlerImp : IntegrationHandler, KoinComponent {
    val appComponent by inject<AppComponent>()
    val downloadSystem by inject<DownloadSystem>()
    val queueManager by inject<QueueManager>()
    val appSettings by inject<AppRepository>()
    private val downloaderInUiRegistry by inject<DownloaderInUiRegistry>()

    override suspend fun addDownloadByGui(
        request: AddDownloadsFromIntegration
    ) {
        val options = request.options
        // Playlist/channel links are expanded into their individual videos
        // before they reach the add dialog.
        val items = request.items.flatMap { item ->
            if (item is YtDlpDownloadCredentialsFromIntegration) {
                downloaderInUiRegistry.expandLinks(listOf(item.link)).map { expandedLink ->
                    item.copy(link = expandedLink)
                }
            } else {
                listOf(item)
            }
        }
        appComponent.externalCredentialComingIntoApp(
            items.map {
                convertToDownloadSystemCredentials(it)
            },
            options = ImportOptions(
                silentImport = if (options.silentAdd) {
                    SilentImportOptions(
                        silentDownload = options.silentStart
                    )
                } else null
            )
        )
    }

    override fun listQueues(): List<ApiQueueModel> {
        return queueManager.getAll().map { downloadQueue ->
            val queueModel = downloadQueue.getQueueModel()
            ApiQueueModel(id = queueModel.id, name = queueModel.name)
        }
    }

    override suspend fun addDownload(task: NewDownloadTask): Long {
        val addDownloaderInUiProps = convertToDownloadSystemCredentials(task.downloadSource)
        val downloaderInUi = downloaderInUiRegistry.getDownloaderOf(
            addDownloaderInUiProps.credentials
        ) ?: error("Downloader for ${addDownloaderInUiProps.credentials::class.qualifiedName} not found")
        val downloadItem = downloaderInUi.createBareDownloadItem(
            addDownloaderInUiProps.credentials,
            basicDownloadItem = BasicDownloadItem(
                folder = task.folder ?: appSettings.saveLocation.value,
                name = task.name ?: addDownloaderInUiProps.extraConfig.suggestedName
                ?: task.downloadSource.link.substringAfterLast("/"),
            ),
        )
        val id = downloadSystem.addDownload(
            newDownload = NewDownloadItemProps(
                downloadItem = downloadItem,
                onDuplicateStrategy = OnDuplicateStrategy.default(),
                extraConfig = null,
                context = EmptyContext,
            ),
            queueId = task.queueId,
            categoryId = task.categoryId,
        )
        val queueId = task.queueId
        // either start the queue or manually start the download
        // both of them at the same time is not good idea
        if (task.startQueue && queueId != null) {
            val queue = queueManager.getQueue(queueId)
            queue.start()
        } else {
            if (task.startDownload) {
                downloadSystem.userManualResume(id)
            }
        }
        return id
    }

    companion object {
        private fun convertToDownloadSystemCredentials(it: IDownloadCredentialsFromIntegration): AddDownloadCredentialsInUiProps {
            val credentials = when (it) {
                is HttpDownloadCredentialsFromIntegration -> {
                    HttpDownloadCredentials(
                        link = it.link,
                        headers = it.headers,
                        downloadPage = it.downloadPage,
                    )
                }

                is HLSDownloadCredentialsFromIntegration -> {
                    HLSDownloadCredentials(
                        link = it.link,
                        headers = it.headers,
                        downloadPage = it.downloadPage,
                    )
                }

                is YtDlpDownloadCredentialsFromIntegration -> {
                    YtDlpDownloadCredentials(
                        link = it.link,
                        headers = it.headers,
                        downloadPage = it.downloadPage,
                    )
                }
            }
            return AddDownloadCredentialsInUiProps(
                credentials = credentials,
                extraConfig = AddDownloadCredentialsInUiProps.Configs(
                    suggestedName = it.suggestedName,
                )
            )
        }
    }
}
