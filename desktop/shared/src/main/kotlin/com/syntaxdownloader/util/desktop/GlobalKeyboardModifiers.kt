package com.syntaxdownloader.util.desktop

import androidx.compose.ui.input.pointer.isCtrlPressed
import androidx.compose.ui.input.pointer.isShiftPressed
import androidx.compose.ui.platform.WindowInfo

fun isCtrlPressed(windowInfo: WindowInfo): Boolean {
    val keyboardModifiers = windowInfo.keyboardModifiers
    return keyboardModifiers.isCtrlPressed
}

fun isShiftPressed(windowInfo: WindowInfo): Boolean {
    return windowInfo.keyboardModifiers.isShiftPressed
}
