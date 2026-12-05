package com.syntaxdownloader.shared.downloaderinui.ytdlp.edit

import com.syntaxdownloader.downloader.downloaditem.IDownloadItem
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadItem
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpResponseInfo
import com.syntaxdownloader.shared.downloaderinui.DownloadSize
import com.syntaxdownloader.shared.downloaderinui.edit.CanEditDownloadResult
import com.syntaxdownloader.shared.downloaderinui.edit.CanEditWarnings
import com.syntaxdownloader.shared.downloaderinui.edit.DownloadConflictDetector
import com.syntaxdownloader.shared.downloaderinui.edit.EditDownloadChecker
import com.syntaxdownloader.shared.downloaderinui.ytdlp.YtDlpLinkChecker
import com.syntaxdownloader.util.FileNameValidator
import com.syntaxdownloader.util.HttpUrlUtils
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.launchIn
import kotlinx.coroutines.flow.onEach

class YtDlpEditDownloadChecker(
    currentDownloadItem: MutableStateFlow<YtDlpDownloadItem>,
    editedDownloadItem: MutableStateFlow<YtDlpDownloadItem>,
    conflictDetector: DownloadConflictDetector,
    scope: CoroutineScope,
    linkChecker: YtDlpLinkChecker,
) : EditDownloadChecker<YtDlpDownloadItem, YtDlpDownloadCredentials, YtDlpResponseInfo, DownloadSize.Bytes, YtDlpLinkChecker>(
    currentDownloadItem = currentDownloadItem,
    editedDownloadItem = editedDownloadItem,
    conflictDetector = conflictDetector,
    scope = scope,
    linkChecker = linkChecker,
) {
    init {
        editedDownloadItem
            .onEach {
                _canEditResult.value = CanEditDownloadResult.Waiting
            }.launchIn(scope)
    }

    override fun check() {
        _canEditResult.value = CanEditDownloadResult.Waiting
        _canEditResult.value = check(
            current = currentDownloadItem.value,
            edited = editedDownloadItem.value,
            newLength = linkChecker.downloadSize.value?.bytes,
        )
    }

    private fun check(
        current: YtDlpDownloadItem,
        edited: YtDlpDownloadItem,
        newLength: Long?,
    ): CanEditDownloadResult {
        if (current == edited) {
            return CanEditDownloadResult.NothingChanged
        }
        if (!HttpUrlUtils.isValidUrl(edited.link)) {
            return CanEditDownloadResult.InvalidURL
        }
        if (edited.name != current.name) {
            if (!FileNameValidator.isValidFileName(edited.name)) {
                return CanEditDownloadResult.InvalidFileName
            }
            if (conflictDetector.checkAlreadyExists(current, edited)) {
                return CanEditDownloadResult.FileNameAlreadyExists
            }
        }
        val warnings = mutableListOf<CanEditWarnings>()
        if (current.contentLength != newLength && newLength != null) {
            warnings.add(
                CanEditWarnings.FileSizeNotMatch(
                    currentSize = current.contentLength,
                    newSize = newLength ?: IDownloadItem.LENGTH_UNKNOWN,
                )
            )
        }
        return CanEditDownloadResult.CanEdit(warnings)
    }
}
