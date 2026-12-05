package com.syntaxdownloader

import java.io.File

fun interface UpdateDownloadLocationProvider {
    fun getSaveLocation(): File
}