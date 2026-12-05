package com.syntaxdownloader.shared.util.extractors.linkextractor

import com.syntaxdownloader.shared.util.extractors.Extractor
import com.syntaxdownloader.downloader.downloaditem.IDownloadCredentials


interface DownloadCredentialExtractor<T> : Extractor<T, List<IDownloadCredentials>> {
    override fun extract(input: T): List<IDownloadCredentials>
}

