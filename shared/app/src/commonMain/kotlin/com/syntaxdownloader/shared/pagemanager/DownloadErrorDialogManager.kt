package com.syntaxdownloader.shared.pagemanager

import com.syntaxdownloader.shared.util.downloaderror.DownloadErrorReason
import com.syntaxdownloader.downloader.downloaditem.IDownloadItem

interface DownloadErrorDialogManager {
    fun openDownloadErrorDialog(downloadItem: IDownloadItem, reason: DownloadErrorReason)
    fun closeDownloadErrorDialog()
}
