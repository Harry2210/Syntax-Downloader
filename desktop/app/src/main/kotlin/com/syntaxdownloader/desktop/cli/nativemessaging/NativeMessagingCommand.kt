package com.syntaxdownloader.desktop.cli.nativemessaging

import com.syntaxdownloader.desktop.AppArguments
import com.syntaxdownloader.desktop.cli.nativemessaging.install.NativeMessagingInstallCommand
import com.syntaxdownloader.desktop.cli.nativemessaging.run.NativeMessagingRunRunCommand
import com.syntaxdownloader.desktop.cli.nativemessaging.uninstall.NativeMessagingUninstallCommand
import com.github.ajalt.clikt.command.SuspendingCliktCommand
import com.github.ajalt.clikt.core.subcommands

class NativeMessagingCommand : SuspendingCliktCommand(
    "native-messaging"
) {

    init {
        subcommands(
            NativeMessagingInstallCommand(),
            NativeMessagingUninstallCommand(),
            NativeMessagingRunRunCommand(),
        )
    }

    override suspend fun run() = Unit
}

