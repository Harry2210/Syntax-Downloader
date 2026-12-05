package com.syntaxdownloader.shared.util.keepawake

actual fun platformKeepAwake(): KeepAwake {
    return WindowsKeepAwake()
}
