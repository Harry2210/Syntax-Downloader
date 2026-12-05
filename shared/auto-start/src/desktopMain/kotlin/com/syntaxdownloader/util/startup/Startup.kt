package com.syntaxdownloader.util.startup

import com.syntaxdownloader.util.platform.Platform

actual object Startup {
    /**
     * Add file to startup
     * @param name Name of key/file
     * @param path Path to file
     * @throws Exception
     */
    @Throws(Exception::class)
    fun getStartUpManagerForDesktop(
        name: String,
        path: String?,
        args: List<String>,
        packageName: String,
    ): AbstractDesktopStartupManager {
        if (path==null){
            //there is no installation path provided so we use no-op
            return noImplStartUpManager()
        }
        return when (Platform.getCurrentPlatform()) {
            Platform.Desktop.Windows -> WindowsStartupDesktop(name, path, args)
            Platform.Android -> error("this code should not be called in android")
        }
    }

    private fun noImplStartUpManager(): HeadlessStartupDesktop {
        return HeadlessStartupDesktop("", "", emptyList())
    }
}
