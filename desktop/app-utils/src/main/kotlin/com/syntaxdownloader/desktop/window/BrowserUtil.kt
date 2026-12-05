package com.syntaxdownloader.desktop.window

import com.syntaxdownloader.shared.util.BrowserType
import java.io.File


abstract class Browser {
    abstract fun getPossibleExecutablePaths(): List<File>

    fun isInstalled(): Boolean {
        return getExecutablePath() != null
    }

    open fun openLink(url: String): Boolean {
        val executablePath = getExecutablePath()
        if (executablePath == null) {
            return false
        }
        Runtime.getRuntime().exec(arrayOf(executablePath.path, url))
        return true
    }

    fun getExecutablePath(): File? {
        return getPossibleExecutablePaths().firstOrNull { it.exists() }
    }

    companion object {
        fun getBrowserByType(type: BrowserType): Browser? {
            return when (type) {
                BrowserType.Chrome -> ChromeBrowser
                BrowserType.Firefox -> FirefoxBrowser
                BrowserType.Edge -> EdgeBrowser
                BrowserType.Opera -> OperaBrowser
            }
        }
    }
}

object FirefoxBrowser : Browser() {
    override fun getPossibleExecutablePaths(): List<File> {
        val firefoxExe = "Mozilla Firefox\\firefox.exe"
        return buildList {
            listOf(
                "ProgramW6432",
                "ProgramFiles",
                "ProgramFiles(x86)",
                "LOCALAPPDATA",
            ).forEach {
                System.getenv(it)?.let { path ->
                    add(File(path, firefoxExe))
                }
            }
        }
    }
}

object ChromeBrowser : Browser() {
    override fun getPossibleExecutablePaths(): List<File> {
        val chromeExe = "Google\\Chrome\\Application\\chrome.exe"
        return buildList {
            listOf(
                "ProgramW6432",
                "PROGRAMFILES",
                "PROGRAMFILES(X86)",
                "LOCALAPPDATA",
            ).forEach {
                System.getenv(it)?.let { path ->
                    add(File(path, chromeExe))
                }
            }
        }
    }
}

object EdgeBrowser : Browser() {
    override fun getPossibleExecutablePaths(): List<File> {
        val child = "Microsoft\\Edge\\Application\\msedge.exe"
        return buildList {
            listOf(
                "ProgramW6432",
                "PROGRAMFILES",
                "PROGRAMFILES(X86)",
                "LOCALAPPDATA",
            ).forEach {
                System.getenv(it)?.let { path ->
                    add(File(path, child))
                }
            }
        }
    }
}

object OperaBrowser : Browser() {
    override fun getPossibleExecutablePaths(): List<File> {
        val relativeExe = "Opera\\launcher.exe"
        return buildList {
            System.getenv("LOCALAPPDATA")?.let { path ->
                add(File(path, "Programs\\$relativeExe"))
            }
            listOf(
                "ProgramW6432",
                "PROGRAMFILES",
                "PROGRAMFILES(X86)",
            ).forEach {
                System.getenv(it)?.let { path ->
                    add(File(path, relativeExe))
                }
            }
        }

    }

}

