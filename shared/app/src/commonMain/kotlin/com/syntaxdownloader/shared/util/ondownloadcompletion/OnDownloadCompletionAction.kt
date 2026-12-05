package com.syntaxdownloader.shared.util.ondownloadcompletion

import com.syntaxdownloader.downloader.downloaditem.IDownloadItem

interface OnDownloadCompletionAction {
    suspend fun onDownloadCompleted(downloadItem: IDownloadItem)
}
