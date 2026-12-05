package com.syntaxdownloader.shared.util.downloaderror

interface IDownloadErrorMapperRegistry {
    fun getReason(throwable: Throwable): DownloadErrorReason?
}
