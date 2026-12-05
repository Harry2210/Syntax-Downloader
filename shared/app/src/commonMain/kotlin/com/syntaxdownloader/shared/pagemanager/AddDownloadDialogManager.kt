package com.syntaxdownloader.shared.pagemanager

import com.syntaxdownloader.shared.pages.adddownload.AddDownloadCredentialsInUiProps
import com.syntaxdownloader.shared.pages.adddownload.ImportOptions

interface AddDownloadDialogManager {
    fun closeAddDownloadDialog()
    fun openAddDownloadDialog(
        links: List<AddDownloadCredentialsInUiProps>,
        importOptions: ImportOptions = ImportOptions(),
    )
}
