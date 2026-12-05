package com.syntaxdownloader.shared.downloaderinui.ytdlp

import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadCredentials
import com.syntaxdownloader.downloader.downloaditem.ytdlp.YtDlpDownloadItem
import com.syntaxdownloader.shared.downloaderinui.CredentialAndItemMapper

class YtDlpItemToCredentialMapper : CredentialAndItemMapper<YtDlpDownloadCredentials, YtDlpDownloadItem> {
    override fun itemToCredentials(item: YtDlpDownloadItem): YtDlpDownloadCredentials {
        return YtDlpDownloadCredentials(
            link = item.link,
            downloadPage = item.downloadPage,
            headers = item.headers,
            username = item.username,
            password = item.password,
            userAgent = item.userAgent,
        )
    }

    override fun appliedCredentialsToItem(
        item: YtDlpDownloadItem,
        credentials: YtDlpDownloadCredentials,
    ): YtDlpDownloadItem {
        return item.copy().withCredentials(credentials)
    }

    override fun itemWithEditedName(
        item: YtDlpDownloadItem,
        name: String,
    ): YtDlpDownloadItem {
        return item.copy(name = name)
    }

    override fun credentialsWithEditedLink(
        credentials: YtDlpDownloadCredentials,
        link: String,
    ): YtDlpDownloadCredentials {
        return credentials.copy(link = link)
    }
}
