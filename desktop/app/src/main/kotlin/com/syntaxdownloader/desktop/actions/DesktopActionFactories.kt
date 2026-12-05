package com.syntaxdownloader.desktop.actions

import com.syntaxdownloader.desktop.DesktopDownloadDialogManager
import com.syntaxdownloader.shared.action.createStopAllAction
import com.syntaxdownloader.shared.util.DownloadSystem
import com.syntaxdownloader.downloader.queue.DownloadQueue
import com.syntaxdownloader.util.compose.action.AnAction
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.flow.StateFlow


fun createDesktopStopAllAction(
    scope: CoroutineScope,
    downloadSystem: DownloadSystem,
    desktopDownloadDialogManager: DesktopDownloadDialogManager,
    activeQueuesFlow: StateFlow<List<DownloadQueue>>
): AnAction {
    return createStopAllAction(
        scope = scope,
        downloadSystem = downloadSystem,
        activeQueuesFlow = activeQueuesFlow,
        extraJobs = {
            val activeDownloadIds = downloadSystem.downloadMonitor.activeDownloadListFlow.value.map { it.id }
            desktopDownloadDialogManager.closeDownloadDialog(activeDownloadIds)
        }
    )
}
