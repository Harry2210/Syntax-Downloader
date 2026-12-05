package com.syntaxdownloader.shared.pages.home

import com.syntaxdownloader.util.compose.StringSource

data class CopyDownloadAsQRCode(
    val title: StringSource,
    val qrCode: String,
)
