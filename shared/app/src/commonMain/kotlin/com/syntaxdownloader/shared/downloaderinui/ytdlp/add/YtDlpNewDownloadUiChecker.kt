package com.syntaxdownloader.shared.downloaderinui.ytdlp.add

import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpResponseInfo
import com.syntaxdownloader.shared.downloaderinui.DownloadSize
import com.syntaxdownloader.shared.downloaderinui.LinkCheckerFactory
import com.syntaxdownloader.shared.downloaderinui.add.NewDownloadUiChecker
import com.syntaxdownloader.shared.downloaderinui.ytdlp.YtDlpLinkChecker
import com.syntaxdownloader.shared.util.DownloadSystem
import kotlinx.coroutines.CoroutineScope

class YtDlpNewDownloadUiChecker(
    initialCredentials: YtDlpDownloadCredentials,
    linkCheckerFactory: LinkCheckerFactory<YtDlpDownloadCredentials, YtDlpResponseInfo, DownloadSize.Bytes, YtDlpLinkChecker>,
    initialFolder: String,
    initialName: String,
    downloadSystem: DownloadSystem,
    scope: CoroutineScope,
) : NewDownloadUiChecker<YtDlpDownloadCredentials, YtDlpResponseInfo, DownloadSize.Bytes, YtDlpLinkChecker>(
    initialCredentials = initialCredentials,
    linkCheckerFactory = linkCheckerFactory,
    initialFolder = initialFolder,
    initialName = initialName,
    downloadSystem = downloadSystem,
    scope = scope,
)
