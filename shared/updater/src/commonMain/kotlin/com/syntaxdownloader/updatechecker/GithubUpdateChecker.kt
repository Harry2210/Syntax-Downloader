package com.syntaxdownloader.updatechecker

import com.syntaxdownloader.github.GithubApi
import com.syntaxdownloader.InstallableArch
import io.github.z4kn4fein.semver.Version
import com.syntaxdownloader.util.platform.Arch
import com.syntaxdownloader.util.platform.Platform

class GithubUpdateChecker(
    currentVersion: Version,
    private val githubApi: GithubApi,
) : UpdateChecker(currentVersion) {
    override suspend fun getMyPlatformLatestVersion(): UpdateInfo {
        return getLatestVersionsForThisDevice()
    }

    private suspend fun getLatestVersionsForThisDevice(): UpdateInfo {
        val release = githubApi.getUpdateManifest()
        val currentPlatform = Platform.getCurrentPlatform()
        val currentArch = Arch.getCurrentArch()
        val versionText = release.version.removePrefix("v")
        val versionParts = versionText.substringBefore('-').split(".")
        val normalizedVersion = if (versionParts.size == 2) {
            "${versionText}.0"
        } else {
            versionText
        }
        val version = Version.parse(normalizedVersion)
        val downloadUrl = release.downloadUrl
        val assetName = downloadUrl
            .takeIf { it.startsWith("https://") }
            ?.substringBefore('?')
            ?.substringAfterLast('/')
            ?.takeIf { it.isNotBlank() }
        val updateSources = if (
            currentPlatform == Platform.Desktop.Windows &&
            assetName?.endsWith(".exe", ignoreCase = true) == true
        ) {
            listOf(
                UpdateSource.DirectDownloadLink(
                    link = downloadUrl,
                    name = assetName,
                    hash = null,
                    installableArch = InstallableArch.Universal,
                )
            )
        } else {
            emptyList()
        }
        return UpdateInfo(
            version = version,
            platform = currentPlatform,
            arch = currentArch,
            changeLog = release.name,
            updateSource = updateSources
        )
    }
}
