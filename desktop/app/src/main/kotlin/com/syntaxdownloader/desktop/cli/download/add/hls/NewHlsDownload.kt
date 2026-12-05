package com.syntaxdownloader.desktop.cli.download.add.hls

import com.syntaxdownloader.desktop.cli.download.add.shared.BaseNewDownload
import com.syntaxdownloader.integration.model.HLSDownloadCredentialsFromIntegration
import com.syntaxdownloader.integration.model.IDownloadCredentialsFromIntegration

class NewHlsDownload : BaseNewDownload("hls") {

    val link by linkOption()
    val headers by headersOption()


    override fun createDownload(): IDownloadCredentialsFromIntegration {
        return HLSDownloadCredentialsFromIntegration(
            link = link,
            headers = headers.toMap(),
            downloadPage = downloadPage,
        )
    }
}
