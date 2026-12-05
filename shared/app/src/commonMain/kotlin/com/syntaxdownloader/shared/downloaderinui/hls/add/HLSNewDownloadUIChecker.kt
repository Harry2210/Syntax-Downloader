package com.syntaxdownloader.shared.downloaderinui.hls.add

import com.syntaxdownloader.shared.downloaderinui.DownloadSize
import com.syntaxdownloader.shared.downloaderinui.add.NewDownloadUiChecker
import com.syntaxdownloader.shared.downloaderinui.LinkCheckerFactory
import com.syntaxdownloader.downloader.downloaditem.hls.HLSDownloadCredentials
import com.syntaxdownloader.shared.downloaderinui.hls.HLSLinkChecker
import com.syntaxdownloader.downloader.downloaditem.hls.HLSResponseInfo
import com.syntaxdownloader.shared.util.DownloadSystem
import kotlinx.coroutines.CoroutineScope

class HLSNewDownloadUIChecker(
    initCredentials: HLSDownloadCredentials,
    linkCheckerFactory: LinkCheckerFactory<HLSDownloadCredentials, HLSResponseInfo, DownloadSize.Duration, HLSLinkChecker>,
    initialFolder: String,
    initialName: String,
    downloadSystem: DownloadSystem,
    scope: CoroutineScope,
) : NewDownloadUiChecker<HLSDownloadCredentials, HLSResponseInfo, DownloadSize.Duration, HLSLinkChecker>(
    initialCredentials = initCredentials,
    linkCheckerFactory = linkCheckerFactory,
    initialFolder = initialFolder,
    initialName = initialName,
    downloadSystem = downloadSystem,
    scope = scope,
) {
}
