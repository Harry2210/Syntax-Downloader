package com.syntaxdownloader.desktop.pages.category

import com.syntaxdownloader.shared.pagemanager.CategoryDialogManager
import com.syntaxdownloader.shared.pages.category.CategoryComponent
import kotlinx.coroutines.flow.StateFlow

interface DesktopCategoryDialogManager : CategoryDialogManager {
    val openedCategoryDialogs: StateFlow<List<CategoryComponent>>
    fun closeCategoryDialog(categoryId: Long)
}
