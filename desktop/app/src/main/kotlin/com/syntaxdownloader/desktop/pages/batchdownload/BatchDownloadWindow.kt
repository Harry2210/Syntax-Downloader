package com.syntaxdownloader.desktop.pages.batchdownload

import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.unit.DpSize
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.v2.WindowBoundsProvider
import androidx.compose.ui.window.v2.WindowPositionProvider
import androidx.compose.ui.window.v2.WindowSizeProvider
import androidx.compose.ui.window.v2.rememberWindowState
import com.syntaxdownloader.desktop.AppComponent
import com.syntaxdownloader.desktop.window.custom.CustomWindow
import com.syntaxdownloader.desktop.window.custom.rememberWindowController
import com.syntaxdownloader.shared.pages.batchdownload.BaseBatchDownloadComponent
import com.syntaxdownloader.shared.util.mvi.HandleEffects
import com.syntaxdownloader.shared.util.rememberChild
import com.syntaxdownloader.shared.util.ui.theme.LocalUiScale
import com.syntaxdownloader.util.desktop.screen.applyUiScale
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.util.compose.resources.myStringResource

@Composable
fun BatchDownloadWindow(appComponent: AppComponent) {
    appComponent.batchDownloadSlot.rememberChild()?.let {
        BatchDownloadWindow(it)
    }
}

@Composable
private fun BatchDownloadWindow(desktopBatchDownloadComponent: DesktopBatchDownloadComponent) {
    CustomWindow(
        state = rememberWindowState(
            initialBoundsProvider = WindowBoundsProvider(
                sizeProvider = WindowSizeProvider.Fixed(
                    size = DpSize(500.dp, 420.dp)
                        .applyUiScale(LocalUiScale.current),
                ),
                positionProvider = WindowPositionProvider.AlignedToScreenAvailableBounds(Alignment.Center)
            )
        ),
        onCloseRequest = desktopBatchDownloadComponent.onClose,
        windowController = rememberWindowController(
            title = myStringResource(Res.string.batch_download),
        ),
    ) {
        HandleEffects(desktopBatchDownloadComponent) {
            when (it) {
                DesktopBatchDownloadComponent.Effects.BringToFront -> window.toFront()
                is BaseBatchDownloadComponent.Effects.PlatformEffects -> {
                    //
                }
            }
        }
        BatchDownload(desktopBatchDownloadComponent)
    }
}
