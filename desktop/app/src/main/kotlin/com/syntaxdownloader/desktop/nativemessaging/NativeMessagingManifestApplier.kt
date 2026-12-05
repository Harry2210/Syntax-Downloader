package com.syntaxdownloader.desktop.nativemessaging

import com.syntaxdownloader.desktop.utils.AppInfo
import com.syntaxdownloader.desktop.utils.isAppInstalled
import com.syntaxdownloader.util.createParentDirectories
import com.syntaxdownloader.util.deleteIfExists
import com.syntaxdownloader.util.desktop.WindowsRegistry
import com.syntaxdownloader.util.writeText
import kotlinx.serialization.json.Json
import okio.Path
import org.koin.core.component.KoinComponent

abstract class NativeMessagingManifestApplier(val json: Json) : KoinComponent {
    protected inline fun <reified T : Any> serialize(data: T): String {
        return json.encodeToString(data)
    }

    abstract fun updateManifests(manifests: NativeMessagingManifests)
    abstract fun removeManifests()

    protected fun writeManifestContent(
        path: Path,
        manifestContent: String
    ) {
        path.createParentDirectories()
        path.writeText(manifestContent)
    }

    companion object {
        fun getForCurrentPlatform(json: Json): NativeMessagingManifestApplier {
            return if (AppInfo.isAppInstalled()) {
                WindowsNativeMessagingManifestApplier(json)
            } else {
                NoOpNativeMessagingApplier(json)
            }
        }
    }
}

class WindowsNativeMessagingManifestApplier(json: Json) : NativeMessagingManifestApplier(json) {
    private val baseNativeMessagingDir get() = AppInfo.definedPaths.configDir / "native_messaging"
    private val firefoxManifestFile get() = baseNativeMessagingDir / "firefox" / "${AppInfo.packageName}.json"
    private val chromeManifestFile get() = baseNativeMessagingDir / "chrome" / "${AppInfo.packageName}.json"
    private val firefoxRegistryPath get() = "HKCU\\SOFTWARE\\Mozilla\\NativeMessagingHosts\\${AppInfo.packageName}"
    private val chromeRegistryPath get() = "HKCU\\SOFTWARE\\Google\\Chrome\\NativeMessagingHosts\\${AppInfo.packageName}"
    private val edgeRegistryPath get() = "HKCU\\SOFTWARE\\Microsoft\\Edge\\NativeMessagingHosts\\${AppInfo.packageName}"

    override fun updateManifests(manifests: NativeMessagingManifests) {
        writeManifestContent(firefoxManifestFile, serialize(manifests.firefoxNativeMessagingManifest))
        WindowsRegistry.setValueInRegistry(
            path = firefoxRegistryPath,
            key = null,
            value = firefoxManifestFile.toString()
        )

        writeManifestContent(chromeManifestFile, serialize(manifests.chromeNativeMessagingManifest))
        WindowsRegistry.setValueInRegistry(
            path = chromeRegistryPath,
            key = null,
            value = chromeManifestFile.toString()
        )
        WindowsRegistry.setValueInRegistry(
            path = edgeRegistryPath,
            key = null,
            value = chromeManifestFile.toString()
        )
    }

    override fun removeManifests() {
        firefoxManifestFile.deleteIfExists()
        WindowsRegistry.removePathInRegistry(path = firefoxRegistryPath)
        chromeManifestFile.deleteIfExists()
        WindowsRegistry.removePathInRegistry(path = chromeRegistryPath)
        WindowsRegistry.removePathInRegistry(path = edgeRegistryPath)
    }
}

class NoOpNativeMessagingApplier(json: Json) : NativeMessagingManifestApplier(json) {
    override fun updateManifests(manifests: NativeMessagingManifests) = Unit

    override fun removeManifests() = Unit
}
