package com.syntaxdownloader.desktop.actions.onevennts

import com.syntaxdownloader.shared.storage.IExtraDownloadSettingsStorage
import com.syntaxdownloader.shared.util.ondownloadcompletion.OnDownloadCompletionAction
import com.syntaxdownloader.downloader.downloaditem.IDownloadItem

class CleanExtraSettingsOnDownloadFinish(
    private val storage: IExtraDownloadSettingsStorage<*>
) : OnDownloadCompletionAction {
    override suspend fun onDownloadCompleted(downloadItem: IDownloadItem) {
        storage.deleteExtraDownloadItemSettings(downloadItem.id)
    }
}
