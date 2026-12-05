package com.syntaxdownloader.shared.pages.adddownload.multiple

import com.syntaxdownloader.shared.util.category.CategorySelectionMode
import com.syntaxdownloader.downloader.NewDownloadItemProps
import kotlinx.coroutines.Deferred

fun interface OnRequestDownloadMultipleItem {
    operator fun invoke(
        items: List<NewDownloadItemProps>,
        categorySelectionMode: CategorySelectionMode?,
    ): Deferred<List<Long>>
}
