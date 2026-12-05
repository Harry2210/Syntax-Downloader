package com.syntaxdownloader.shared.pages.home.category

import com.syntaxdownloader.downloader.downloaditem.DownloadStatus
import com.syntaxdownloader.downloader.monitor.IDownloadItemState
import com.syntaxdownloader.downloader.monitor.statusOrFinished
import com.syntaxdownloader.util.compose.IconSource
import com.syntaxdownloader.util.compose.StringSource

class DownloadStatusCategoryFilterByList(
    name: StringSource,
    icon: IconSource,
    val acceptedStatus: List<DownloadStatus>,
) : DownloadStatusCategoryFilter(name, icon) {
    override fun accept(iDownloadStatus: IDownloadItemState): Boolean {
        return iDownloadStatus
            .statusOrFinished()
            .asDownloadStatus() in acceptedStatus
    }
}
