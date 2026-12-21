package com.syntaxdownloader.shared.downloaderinui.ytdlp.edit

import com.syntaxdownloader.downloader.downloaditem.DownloadJobExtraConfig
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadItem
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpResponseInfo
import com.syntaxdownloader.downloader.downloaditem.ytdlp.applyFrom
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.shared.downloaderinui.DownloadSize
import com.syntaxdownloader.shared.downloaderinui.LinkCheckerFactory
import com.syntaxdownloader.shared.downloaderinui.edit.DownloadConflictDetector
import com.syntaxdownloader.shared.downloaderinui.edit.EditDownloadCheckerFactory
import com.syntaxdownloader.shared.downloaderinui.edit.EditDownloadInputs
import com.syntaxdownloader.shared.downloaderinui.ytdlp.YtDlpItemToCredentialMapper
import com.syntaxdownloader.shared.downloaderinui.ytdlp.YtDlpLinkChecker
import com.syntaxdownloader.shared.ui.configurable.item.BooleanConfigurable
import com.syntaxdownloader.shared.ui.configurable.item.EnumConfigurable
import com.syntaxdownloader.shared.ui.configurable.item.StringConfigurable
import com.syntaxdownloader.shared.ui.configurable.item.ToggleableSpeedLimitConfigurable
import com.syntaxdownloader.shared.util.EmptyStringSource
import com.syntaxdownloader.shared.util.SizeAndSpeedUnitProvider
import com.syntaxdownloader.shared.util.convertPositiveSpeedToHumanReadable
import com.syntaxdownloader.util.compose.StringSource
import com.syntaxdownloader.util.compose.asStringSource
import com.syntaxdownloader.util.flow.mapTwoWayStateFlow
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow

class YtDlpEditDownloadInputs(
    currentDownloadItem: MutableStateFlow<YtDlpDownloadItem>,
    editedDownloadItem: MutableStateFlow<YtDlpDownloadItem>,
    mapper: YtDlpItemToCredentialMapper,
    conflictDetector: DownloadConflictDetector,
    linkCheckerFactory: LinkCheckerFactory<YtDlpDownloadCredentials, YtDlpResponseInfo, DownloadSize.Bytes, YtDlpLinkChecker>,
    editDownloadCheckerFactory: EditDownloadCheckerFactory<YtDlpDownloadItem, YtDlpDownloadCredentials, YtDlpResponseInfo, DownloadSize.Bytes, YtDlpLinkChecker>,
    scope: CoroutineScope,
    private val sizeAndSpeedUnitProvider: SizeAndSpeedUnitProvider,
) : EditDownloadInputs<
    YtDlpDownloadItem,
    YtDlpDownloadCredentials,
    YtDlpResponseInfo,
    DownloadSize.Bytes,
    YtDlpLinkChecker,
    YtDlpItemToCredentialMapper,
    >(
    currentDownloadItem = currentDownloadItem,
    editedDownloadItem = editedDownloadItem,
    mapper = mapper,
    scope = scope,
    conflictDetector = conflictDetector,
    linkCheckerFactory = linkCheckerFactory,
    editDownloadCheckerFactory = editDownloadCheckerFactory,
) {
    override val configurableList = listOf(
        ToggleableSpeedLimitConfigurable(
            Res.string.download_item_settings_speed_limit.asStringSource(),
            Res.string.download_item_settings_speed_limit_description.asStringSource(),
            backedBy = editedDownloadItem.mapTwoWayStateFlow(
                map = { it.speedLimit },
                unMap = { copy(speedLimit = it) }
            ),
            describe = {
                if (it == 0L) Res.string.unlimited.asStringSource()
                else convertPositiveSpeedToHumanReadable(
                    it,
                    sizeAndSpeedUnitProvider.speedUnit.value,
                ).asStringSource()
            }
        ),
        EnumConfigurable<Int?>(
            title = "Video quality".asStringSource(),
            description = "Preferred maximum video quality. \"Best\" uses the highest compatible quality.".asStringSource(),
            backedBy = editedDownloadItem.mapTwoWayStateFlow(
                map = { it.videoQualityHeight },
                unMap = { copy(videoQualityHeight = it) }
            ),
            itemTitle = {
                it?.let { height -> "${height}p".asStringSource() } ?: "Best".asStringSource()
            },
            possibleValues = listOf(null, 1080, 720, 480, 360),
        ),
        BooleanConfigurable(
            title = "Audio only".asStringSource(),
            description = "Download only the audio track.".asStringSource(),
            backedBy = editedDownloadItem.mapTwoWayStateFlow(
                map = { it.audioOnly },
                unMap = { copy(audioOnly = it) }
            ),
            describe = { if (it) "On".asStringSource() else "Off".asStringSource() },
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
        StringConfigurable(
            title = "Cookies".asStringSource(),
            description = "Optional. Paste a Cookie header or the path to a cookies.txt file to download age-restricted or account-only videos.".asStringSource(),
            backedBy = editedDownloadItem.mapTwoWayStateFlow(
                map = { item ->
                    item.headers?.entries
                        ?.firstOrNull { it.key.equals("Cookie", ignoreCase = true) }
                        ?.value
                        .orEmpty()
                },
                unMap = { value ->
                    val newHeaders = headers.orEmpty().toMutableMap()
                    newHeaders.keys
                        .filter { it.equals("Cookie", ignoreCase = true) }
                        .forEach { newHeaders.remove(it) }
                    if (value.isNotBlank()) {
                        newHeaders["Cookie"] = value.trim()
                    }
                    copy(headers = newHeaders.ifEmpty { null })
                }
            ),
            describe = { EmptyStringSource }
        ),
    )

    override val downloadJobConfig: StateFlow<DownloadJobExtraConfig?> = MutableStateFlow(null)

    override fun applyEditedItemTo(item: YtDlpDownloadItem) {
        item.applyFrom(editedDownloadItem.value)
    }

    override fun downloadSizeToStringSource(downloadSize: DownloadSize.Bytes): StringSource {
        return downloadSize.asStringSource(sizeAndSpeedUnitProvider.sizeUnit.value)
    }
}
