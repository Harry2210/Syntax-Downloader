package com.syntaxdownloader.shared.downloaderinui.http.add

import com.syntaxdownloader.shared.downloaderinui.DownloadSize
import com.syntaxdownloader.shared.util.DownloadSystem
import com.syntaxdownloader.shared.downloaderinui.add.NewDownloadUiChecker
import com.syntaxdownloader.shared.downloaderinui.LinkCheckerFactory
import com.syntaxdownloader.downloader.connection.response.HttpResponseInfo
import com.syntaxdownloader.downloader.downloaditem.http.HttpDownloadCredentials
import kotlinx.coroutines.CoroutineScope

class HttpNewDownloadUiChecker(
    initialCredentials: HttpDownloadCredentials = HttpDownloadCredentials.Companion.empty(),
    linkCheckerFactory: LinkCheckerFactory<HttpDownloadCredentials, HttpResponseInfo, DownloadSize.Bytes, HttpLinkChecker>,
    initialFolder: String,
    initialName: String = "",
    downloadSystem: DownloadSystem,
    scope: CoroutineScope,
) : NewDownloadUiChecker<HttpDownloadCredentials, HttpResponseInfo, DownloadSize.Bytes, HttpLinkChecker>(
    initialCredentials, linkCheckerFactory, initialFolder, initialName, downloadSystem, scope
) {
}
