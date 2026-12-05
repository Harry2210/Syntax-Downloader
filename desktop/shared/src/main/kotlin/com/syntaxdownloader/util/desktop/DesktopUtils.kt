package com.syntaxdownloader.util.desktop

import com.syntaxdownloader.util.desktop.poweraction.PowerAction
import com.syntaxdownloader.util.desktop.utils.windows.WindowsUtils


interface DesktopUtils {
    fun openSystemProxySettings()
    fun powerAction(): PowerAction

    companion object : DesktopUtils by getDesktopUtilOfCurrentOS()
}

private fun getDesktopUtilOfCurrentOS(): DesktopUtils = WindowsUtils()

