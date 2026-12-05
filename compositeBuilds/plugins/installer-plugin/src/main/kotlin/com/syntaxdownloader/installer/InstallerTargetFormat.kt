package com.syntaxdownloader.installer

import com.syntaxdownloader.util.platform.Platform


enum class InstallerTargetFormat(
    val id: String,
    val targetOS: Platform,
) {
    Exe("exe", Platform.Desktop.Windows);

    val isCompatibleWithCurrentOS: Boolean by lazy { isCompatibleWith(Platform.getCurrentPlatform()) }

    fun isCompatibleWith(os: Platform): Boolean = os == targetOS

    val outputDirName: String
        get() = id

    val fileExt: String
        get() {
            return ".$id"
        }
}
