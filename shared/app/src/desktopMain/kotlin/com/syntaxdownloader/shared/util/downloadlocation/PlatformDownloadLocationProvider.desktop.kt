package com.syntaxdownloader.shared.util.downloadlocation

import com.syntaxdownloader.shared.util.SystemDownloadLocationProvider
import com.syntaxdownloader.util.platform.Platform

actual fun getPlatformDownloadLocationProvider(): SystemDownloadLocationProvider {
    return when (Platform.getCurrentPlatform()) {
        Platform.Desktop.Windows -> WindowsDownloadLocationProvider()
        Platform.Android -> error("this code should not be called in android")
    }
}
