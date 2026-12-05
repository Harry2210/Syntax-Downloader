package com.syntaxdownloader.shared.downloaderinui.ytdlp.add

import com.syntaxdownloader.downloader.downloaditem.DownloadJobExtraConfig
import com.syntaxdownloader.downloader.downloaditem.DownloadStatus
import com.syntaxdownloader.downloader.downloaditem.IDownloadItem
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadItem
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpResponseInfo
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.shared.downloaderinui.DownloadSize
import com.syntaxdownloader.shared.downloaderinui.add.NewDownloadInputs
import com.syntaxdownloader.shared.downloaderinui.http.applyToHttpDownload
import com.syntaxdownloader.shared.downloaderinui.ytdlp.YtDlpLinkChecker
import com.syntaxdownloader.shared.ui.configurable.item.StringConfigurable
import com.syntaxdownloader.shared.ui.configurable.item.ToggleableSpeedLimitConfigurable
import com.syntaxdownloader.shared.util.EmptyStringSource
import com.syntaxdownloader.shared.util.SizeAndSpeedUnitProvider
import com.syntaxdownloader.shared.util.convertPositiveSpeedToHumanReadable
import com.syntaxdownloader.shared.util.perhostsettings.PerHostSettingsItem
import com.syntaxdownloader.util.compose.StringSource
import com.syntaxdownloader.util.compose.asStringSource
import com.syntaxdownloader.util.flow.combineStateFlows
import com.syntaxdownloader.util.flow.mapTwoWayStateFlow
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow

class YtDlpNewDownloadInputs(
    downloadUiChecker: YtDlpNewDownloadUiChecker,
    private val scope: CoroutineScope,
    private val sizeAndSpeedUnitProvider: SizeAndSpeedUnitProvider,
) : NewDownloadInputs<
    YtDlpDownloadItem,
    YtDlpDownloadCredentials,
    YtDlpResponseInfo,
    DownloadSize.Bytes,
    YtDlpLinkChecker,
    >(downloadUiChecker) {

    private var speedLimit = MutableStateFlow(0L)

    override val downloadItem: StateFlow<YtDlpDownloadItem> = combineStateFlows(
        credentials,
        folder,
        name,
        downloadSize,
        speedLimit,
    ) { credentials, folder, name, length, speedLimit ->
        YtDlpDownloadItem(
            id = -1,
            folder = folder,
            name = name,
            link = credentials.link,
            contentLength = length?.bytes ?: IDownloadItem.LENGTH_UNKNOWN,
            dateAdded = openedTime,
            startTime = null,
            completeTime = null,
            status = DownloadStatus.Added,
            speedLimit = speedLimit,
            duration = downloadUiChecker.responseInfo.value?.duration,
        ).withCredentials(credentials)
    }

    override val downloadJobConfig: StateFlow<DownloadJobExtraConfig?> = MutableStateFlow(null)

    override fun applyHostSettingsToExtraConfig(extraConfig: PerHostSettingsItem) {
        extraConfig.applyToHttpDownload(
            setUsername = { setCredentials(credentials.value.copy(username = it)) },
            setPassword = { setCredentials(credentials.value.copy(password = it)) },
            setUserAgent = { setCredentials(credentials.value.copy(userAgent = it)) },
            setThreadCount = {},
            setSpeedLimit = { speedLimit.value = it },
        )
    }

    override val configurableList = listOf(
        ToggleableSpeedLimitConfigurable(
            Res.string.download_item_settings_speed_limit.asStringSource(),
            Res.string.download_item_settings_speed_limit_description.asStringSource(),
            backedBy = speedLimit,
            describe = {
                if (it == 0L) Res.string.unlimited.asStringSource()
                else convertPositiveSpeedToHumanReadable(
                    it,
                    sizeAndSpeedUnitProvider.speedUnit.value,
                ).asStringSource()
            }
        ),
        StringConfigurable(
            Res.string.download_item_settings_user_agent.asStringSource(),
            Res.string.download_item_settings_user_agent_description.asStringSource(),
            backedBy = credentials.mapTwoWayStateFlow(
                map = { it.userAgent.orEmpty() },
                unMap = { copy(userAgent = it.takeIf { it.isNotEmpty() }) }
            ),
            describe = { EmptyStringSource }
        ),
        StringConfigurable(
            Res.string.download_item_settings_download_page.asStringSource(),
            Res.string.download_item_settings_download_page_description.asStringSource(),
            backedBy = credentials.mapTwoWayStateFlow(
                map = { it.downloadPage.orEmpty() },
                unMap = { copy(downloadPage = it.takeIf { it.isNotEmpty() }) }
            ),
            describe = { EmptyStringSource }
        ),
    )

    override fun downloadSizeToStringSource(downloadSize: DownloadSize.Bytes): StringSource {
        return downloadSize.asStringSource(sizeAndSpeedUnitProvider.sizeUnit.value)
    }
}
