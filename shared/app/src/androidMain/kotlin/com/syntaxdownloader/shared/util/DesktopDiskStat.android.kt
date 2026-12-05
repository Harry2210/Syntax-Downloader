package com.syntaxdownloader.shared.util

import com.syntaxdownloader.downloader.utils.IDiskStat
import java.io.File

actual typealias PlatformDiskStat = AndroidDiskStat

class AndroidDiskStat : IDiskStat {
    override fun getRemainingSpace(path: File): Long {
        return path.freeSpace
    }
}
