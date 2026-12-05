package com.syntaxdownloader.shared.pages.home

import androidx.compose.runtime.Stable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.syntaxdownloader.shared.pages.home.category.DefinedStatusCategories
import com.syntaxdownloader.shared.pages.home.category.DownloadStatusCategoryFilter
import com.syntaxdownloader.shared.util.category.Category
import com.syntaxdownloader.downloader.db.QueueModel

@Stable
class FilterState {
    var textToSearch by mutableStateOf("")
    var typeCategoryFilter by mutableStateOf(null as Category?)
    var queueFilter by mutableStateOf(null as QueueModel?)
    var statusFilter by mutableStateOf<DownloadStatusCategoryFilter>(DefinedStatusCategories.All)
}
