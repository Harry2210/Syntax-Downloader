package com.syntaxdownloader.downloader.connection

interface UserAgentProvider {
    fun getUserAgent(): String?
}
