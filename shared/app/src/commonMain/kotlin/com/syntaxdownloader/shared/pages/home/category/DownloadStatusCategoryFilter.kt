package com.syntaxdownloader.shared.pages.home.category

import com.syntaxdownloader.downloader.monitor.IDownloadItemState
import com.syntaxdownloader.util.compose.IconSource
import com.syntaxdownloader.util.compose.StringSource

abstract class DownloadStatusCategoryFilter(
    val name: StringSource,
    val icon: IconSource,
) {
    abstract fun accept(iDownloadStatus: IDownloadItemState): Boolean
}
