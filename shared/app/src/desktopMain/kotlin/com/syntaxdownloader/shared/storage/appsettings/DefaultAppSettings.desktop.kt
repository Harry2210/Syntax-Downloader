package com.syntaxdownloader.shared.storage.appsettings

actual object PlatformDefaultSettings : DefaultAppSettings() {
    override val useSparseFileAllocation: Boolean get() = true

    val mergeTopBarWithTitleBar: Boolean get() = true
    val useSystemTray: Boolean get() = true
}