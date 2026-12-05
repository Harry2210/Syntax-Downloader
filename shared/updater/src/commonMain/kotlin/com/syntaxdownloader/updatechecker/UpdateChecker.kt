package com.syntaxdownloader.updatechecker

import io.github.z4kn4fein.semver.Version


abstract class UpdateChecker(
    protected val currentVersion: Version,
) {
    abstract suspend fun getMyPlatformLatestVersion(): UpdateInfo
    suspend fun check(): UpdateInfo? {
        val latest = getMyPlatformLatestVersion()
        val sameReleaseVersion =
            latest.version.major == currentVersion.major &&
                latest.version.minor == currentVersion.minor &&
                latest.version.patch == currentVersion.patch
        if (sameReleaseVersion || latest.version <= currentVersion) {
            return null
        }
        if (latest.updateSource.isEmpty()) {
            return null
        }
        return latest
    }
}