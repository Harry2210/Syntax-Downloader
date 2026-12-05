package com.syntaxdownloader.desktop.pages.singleDownloadPage

import com.syntaxdownloader.desktop.DesktopDownloadDialogManager
import com.syntaxdownloader.desktop.window.custom.CustomWindow
import com.syntaxdownloader.desktop.window.custom.WindowIcon
import com.syntaxdownloader.desktop.window.custom.rememberWindowController
import com.syntaxdownloader.shared.util.ui.icon.MyIcons
import com.syntaxdownloader.shared.util.mvi.HandleEffects
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.unit.DpSize
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.FrameWindowScope
import androidx.compose.ui.window.v2.WindowState
import androidx.compose.ui.window.v2.WindowBoundsProvider
import androidx.compose.ui.window.v2.WindowPositionProvider
import androidx.compose.ui.window.v2.WindowSizeProvider
import androidx.compose.ui.window.v2.rememberWindowState
import com.syntaxdownloader.shared.singledownloadpage.BaseSingleDownloadComponent
import com.syntaxdownloader.shared.util.ui.theme.LocalUiScale
import com.syntaxdownloader.downloader.downloaditem.DownloadJobStatus
import com.syntaxdownloader.downloader.monitor.CompletedDownloadItemState
import com.syntaxdownloader.downloader.monitor.IDownloadItemState
import com.syntaxdownloader.downloader.monitor.ProcessingDownloadItemState
import com.syntaxdownloader.downloader.monitor.statusOrFinished
import com.syntaxdownloader.downloader.utils.ExceptionUtils
import com.syntaxdownloader.util.desktop.screen.applyUiScale
import java.awt.Dimension
import java.awt.Taskbar
import java.awt.Window

@Composable
private fun getDownloadTitle(itemState: IDownloadItemState): String {
    return buildString {
        if (itemState is ProcessingDownloadItemState && itemState.percent != null) {
            append("${itemState.percent}%")
            append(" ")
        }
        append(itemState.name)
    }
}

val LocalSingleDownloadPageSizing =
    compositionLocalOf<SingleProgressDownloadPageSizing> { error("LocalSingleBoxSizing not provided") }

@Stable
class SingleProgressDownloadPageSizing {
    var resizingPartInfo by mutableStateOf(false)
    var partInfoHeight by mutableStateOf(150.dp)
}

@Composable
fun ShowDownloadDialogs(component: DesktopDownloadDialogManager) {
    val openedDownloadDialogs = component.openedDownloadDialogs.collectAsState().value
    for (singleDownloadComponent in openedDownloadDialogs) {
        key(singleDownloadComponent.downloadId) {
            ShowDownloadDialog(singleDownloadComponent)
        }
    }
}

@Composable
private fun ShowDownloadDialog(singleDownloadComponent: DesktopSingleDownloadComponent) {
    val itemState by singleDownloadComponent.itemStateFlow.collectAsState()
    itemState?.let {
        when (it) {
            is CompletedDownloadItemState -> {
                CompletedWindow(
                    singleDownloadComponent,
                    it,
                )
            }

            is ProcessingDownloadItemState -> {
                ProgressWindow(
                    singleDownloadComponent = singleDownloadComponent,
                    itemState = it,
                )
            }
        }
    }
}


@Composable
private fun FrameWindowScope.CommonContent(
    singleDownloadComponent: DesktopSingleDownloadComponent,
    state: WindowState,
    itemState: IDownloadItemState,
) {
    HandleEffects(singleDownloadComponent) {
        when (it) {
            is BaseSingleDownloadComponent.Effects.Platform -> {
                it as DesktopSingleDownloadComponent.Effects
                when (it) {
                    DesktopSingleDownloadComponent.Effects.BringToFront -> {
                        state.requestMinimized(false)
                        window.toFront()
                    }
                }
            }
        }
    }
    WindowIcon(MyIcons.appIcon)
    UpdateTaskBar(window, itemState)
}

@Composable
private fun CompletedWindow(
    singleDownloadComponent: DesktopSingleDownloadComponent,
    itemState: CompletedDownloadItemState,
) {
    val onRequestClose = {
        singleDownloadComponent.close()
    }
    val defaultHeight = 160f
    val defaultWidth = 450f
    val uiScale = LocalUiScale.current
    val state = rememberWindowState(
        initialBoundsProvider = WindowBoundsProvider(
            sizeProvider = WindowSizeProvider.Fixed(
                size = DpSize(
                    height = defaultHeight.dp,
                    width = defaultWidth.dp
                ).applyUiScale(uiScale)
            ),
            positionProvider = WindowPositionProvider.AlignedToScreenAvailableBounds(Alignment.Center)
        )
    )
    CustomWindow(
        state = state,
        onRequestToggleMaximize = null,
        resizable = false,
        alwaysOnTop = true,
        onCloseRequest = onRequestClose,
        minSize = DpSize(defaultWidth.dp, defaultHeight.dp),
        windowController = rememberWindowController(
            title = getDownloadTitle(itemState),
        ),
    ) {
        CommonContent(
            singleDownloadComponent = singleDownloadComponent,
            state = state,
            itemState = itemState,
        )
        var h = defaultHeight
        var w = defaultWidth
        LaunchedEffect(w, h) {
            state.requestSize(
                DpSize(
                    width = w.dp,
                    height = h.dp
                ).applyUiScale(uiScale)
            )
        }
        CompletedDownloadPage(
            singleDownloadComponent,
            itemState,
        )
    }
}

@Composable
private fun ProgressWindow(
    singleDownloadComponent: DesktopSingleDownloadComponent,
    itemState: ProcessingDownloadItemState,
) {
    val onRequestClose = {
        singleDownloadComponent.close()
    }
    val uiScale = LocalUiScale.current
    val defaultHeight = 290f.applyUiScale(uiScale)
    val defaultWidth = 450f.applyUiScale(uiScale)

    val showPartInfo by singleDownloadComponent.showPartInfo.collectAsState()
    val singleDownloadPageSizing = remember(showPartInfo) { SingleProgressDownloadPageSizing() }
    var h = defaultHeight
    var w = defaultWidth
    if (showPartInfo) {
        h += singleDownloadPageSizing.partInfoHeight.value
            .applyUiScale(uiScale)
    }
    val state = rememberWindowState(
        initialBoundsProvider = WindowBoundsProvider(
            sizeProvider = WindowSizeProvider.Fixed(
                height = h.dp,
                width = w.dp,
            ),
            positionProvider = WindowPositionProvider.AlignedToScreenAvailableBounds(Alignment.Center)
        )
    )
    CustomWindow(
        state = state,
        onRequestToggleMaximize = null,
        resizable = false,
        onCloseRequest = onRequestClose,
        minSize = DpSize(defaultWidth.dp, defaultHeight.dp),
        windowController = rememberWindowController(
            title = getDownloadTitle(itemState),
        ),
    ) {
        CommonContent(
            singleDownloadComponent = singleDownloadComponent,
            state = state,
            itemState = itemState,
        )
        LaunchedEffect(w, h) {
            state.requestSize(
                DpSize(
                    width = w.dp,
                    height = h.dp
                )
            )
        }
        CompositionLocalProvider(
            LocalSingleDownloadPageSizing provides singleDownloadPageSizing
        ) {
            ProgressDownloadPage(
                singleDownloadComponent,
                itemState,
            )
        }
    }
}

@Composable
private fun UpdateTaskBar(
    window: Window,
    state: IDownloadItemState,
) {
    val percent = state.getPercent()
    val status = state.statusOrFinished()
    LaunchedEffect(percent, status, window) {
        if (!Taskbar.isTaskbarSupported()) return@LaunchedEffect
        runCatching {
            val taskbar = Taskbar.getTaskbar()
            percent?.let {
                taskbar.setWindowProgressValue(
                    window,
                    percent
                )
            }
            taskbar.setWindowProgressState(
                window,
                when (status) {
                    is DownloadJobStatus.Canceled -> {
                        if (ExceptionUtils.isNormalCancellation(status.e)) {
                            Taskbar.State.PAUSED
                        } else {
                            Taskbar.State.ERROR
                        }
                    }

                    DownloadJobStatus.Downloading,
                    is DownloadJobStatus.Retrying -> {
                        if (percent != null) {
                            Taskbar.State.NORMAL
                        } else {
                            Taskbar.State.INDETERMINATE
                        }
                    }

                    DownloadJobStatus.Resuming -> {
                        Taskbar.State.INDETERMINATE
                    }

                    DownloadJobStatus.Finished -> {
                        Taskbar.State.OFF
                    }

                    DownloadJobStatus.IDLE -> {
                        Taskbar.State.OFF
                    }

                    is DownloadJobStatus.PreparingFile -> {
                        Taskbar.State.INDETERMINATE
                    }
                }
            )
        }
    }
}


private fun IDownloadItemState.getPercent(): Int? {
    return when (this) {
        is CompletedDownloadItemState -> 100
        is ProcessingDownloadItemState -> percent
    }
}

private fun IDownloadItemState.isActive(): Boolean {
    return when (this) {
        is CompletedDownloadItemState -> false
        is ProcessingDownloadItemState -> status is DownloadJobStatus.IsActive
    }
}
