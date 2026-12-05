package com.syntaxdownloader.util.osfileutil

actual fun getPlatformFileUtil(): FileUtils {
    return WindowsFileUtils()
}
