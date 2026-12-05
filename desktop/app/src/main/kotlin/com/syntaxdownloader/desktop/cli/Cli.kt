package com.syntaxdownloader.desktop.cli

import com.syntaxdownloader.desktop.AppArguments
import com.syntaxdownloader.desktop.cli.download.Download
import com.syntaxdownloader.desktop.cli.gui.Gui
import com.syntaxdownloader.desktop.cli.nativemessaging.NativeMessagingCommand
import com.syntaxdownloader.desktop.utils.AppInfo
import com.syntaxdownloader.desktop.utils.AppProperties
import com.syntaxdownloader.desktop.utils.EntryType
import com.syntaxdownloader.desktop.utils.EntrypointInitializer
import com.syntaxdownloader.desktop.utils.isInDebugMode
import com.github.ajalt.clikt.command.SuspendingCliktCommand
import com.github.ajalt.clikt.core.subcommands
import com.github.ajalt.clikt.parameters.options.flag
import com.github.ajalt.clikt.parameters.options.option
import com.github.ajalt.clikt.parameters.options.versionOption
import com.syntaxdownloader.util.logger.AppLogger

class Cli : SuspendingCliktCommand("SyntaxDownloaderCli") {

    val debug by option(AppArguments.Args.DEBUG).flag()

    init {
        versionOption(AppInfo.version.toString())
        subcommands(
            Gui(),
            Download(),
            NativeMessagingCommand(),
        )
    }

    override suspend fun run() {
        EntrypointInitializer.boot(
            debug = debug,
            entryType = EntryType.CLI,
        )
    }

}
