package com.syntaxdownloader.util.platform

import com.syntaxdownloader.util.platform.Platform.Android
import com.syntaxdownloader.util.platform.Platform.Desktop

sealed class Platform(val name: String) {
    data object Android : Platform("Android")
    sealed class Desktop(name: String) : DesktopPlatform,
        Platform(name) {
        data object Windows : Desktop("Windows")
    }

    override fun toString(): String {
        return name
    }

    companion object : PlatformFInder by JvmPlatformFinder() {
        fun fromString(platformName: String): Platform? {
            return when (platformName.lowercase()) {
                "windows" -> Desktop.Windows
                "android" -> Android
                else -> null
            }
        }

        fun fromExecutableFileExtension(fileExtension: String): Platform? {
            return when (fileExtension.lowercase()) {
                "exe", "msi" -> Desktop.Windows
                "apk" -> Android
                else -> null
            }
        }
    }
}

interface PlatformFInder {
    fun getCurrentPlatform(): Platform
}

private class JvmPlatformFinder : PlatformFInder {
    private val _platform by lazy {
        getCurrentPlatformFromJVMProperty()
    }

    private fun isAndroid(): Boolean {
        val vm = System.getProperty("java.vm.name")?.lowercase().orEmpty()
        val vendor = System.getProperty("java.vendor")?.lowercase().orEmpty()
        val isAndroid = "android" in vendor || "dalvik" in vm
        return isAndroid
    }

    private fun getCurrentPlatformFromJVMProperty(): Platform {
        val osString = System.getProperty("os.name").orEmpty().lowercase()
        if (isAndroid()) {
            return Android
        }
        return when {
            osString.contains("windows") -> Desktop.Windows
            else -> error("Syntax-Downloader supports Windows only: $osString")
        }
    }

    override fun getCurrentPlatform(): Platform {
        return _platform
    }
}

sealed interface DesktopPlatform


/**
 * use this only in desktop environments
 */
fun PlatformFInder.asDesktop(): Desktop {
    val platform = getCurrentPlatform()
    if (platform is Desktop) {
        return platform
    } else {
        error("Current platform is not a desktop platform")
    }
}

fun PlatformFInder.isWindows(): Boolean {
    return getCurrentPlatform() == Desktop.Windows
}

fun PlatformFInder.isAndroid(): Boolean {
    return getCurrentPlatform() == Android
}
