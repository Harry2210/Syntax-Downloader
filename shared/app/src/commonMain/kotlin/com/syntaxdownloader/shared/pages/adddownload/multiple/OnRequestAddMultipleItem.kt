package com.syntaxdownloader.shared.pages.adddownload.multiple

import com.syntaxdownloader.shared.util.category.CategorySelectionMode
import com.syntaxdownloader.downloader.NewDownloadItemProps
import kotlinx.coroutines.Deferred

fun interface OnRequestAddMultipleItem {
    operator fun invoke(
        items: List<NewDownloadItemProps>,
        queueId: Long?,
        categorySelectionMode: CategorySelectionMode?,
    ): Deferred<List<Long>>
}
