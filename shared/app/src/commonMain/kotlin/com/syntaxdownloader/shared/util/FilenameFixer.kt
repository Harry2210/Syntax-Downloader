package com.syntaxdownloader.shared.util

import com.syntaxdownloader.util.ifThen
import com.syntaxdownloader.util.platform.Platform
import com.syntaxdownloader.util.platform.isWindows

/**
 * This utility class removes characters that are not supported by the current OS.
 *
 * If additional modifications are required, it may be better to create a separate class for each platform.
 */
object FilenameFixer {
    private const val DEFAULT_REPLACEMENT_CHAR = "_"
    private val illegalChars by lazy {
        when (Platform.getCurrentPlatform()) {
            Platform.Desktop.Windows -> setOf('<', '>', ':', '"', '/', '\\', '|', '?', '*')
            Platform.Android,
                -> setOf('/')
        }
    }

    fun fix(name: String): String {
        return buildString {
            name.forEach { char ->
                append(
                    if (char in illegalChars) {
                        DEFAULT_REPLACEMENT_CHAR
                    } else {
                        char
                    }
                )
            }
        }
            .ifThen(Platform.isWindows()) {
                trimEnd(' ', '.')
            }
    }
}
