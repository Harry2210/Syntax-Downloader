package com.syntaxdownloader.desktop.cli.nativemessaging.uninstall

import com.syntaxdownloader.desktop.AppArguments
import com.syntaxdownloader.desktop.nativemessaging.NativeMessaging
import com.syntaxdownloader.desktop.nativemessaging.host.NativeMessagingHostLauncher
import com.github.ajalt.clikt.command.SuspendingCliktCommand
import com.github.ajalt.clikt.core.Context
import kotlinx.serialization.json.Json

class NativeMessagingUninstallCommand : SuspendingCliktCommand(
    "uninstall"
) {

    override fun help(context: Context): String = "Uninstalls the native messaging host manifest file"

    override suspend fun run() {
        NativeMessaging.getDefault(Json).uninstallManifests()
    }
}
