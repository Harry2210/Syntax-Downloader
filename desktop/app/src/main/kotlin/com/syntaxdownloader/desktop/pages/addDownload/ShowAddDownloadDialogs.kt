package com.syntaxdownloader.desktop.pages.addDownload

import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.key
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.unit.DpSize
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.v2.WindowBoundsProvider
import androidx.compose.ui.window.v2.WindowPositionProvider
import androidx.compose.ui.window.v2.WindowSizeProvider
import androidx.compose.ui.window.v2.rememberWindowState
import com.syntaxdownloader.desktop.DesktopAddDownloadDialogManager
import com.syntaxdownloader.desktop.pages.addDownload.multiple.DesktopAddMultiDownloadComponent
import com.syntaxdownloader.desktop.pages.addDownload.multiple.AddMultiItemPage
import com.syntaxdownloader.desktop.pages.addDownload.single.AddDownloadPage
import com.syntaxdownloader.shared.pages.adddownload.single.BaseAddSingleDownloadComponent
import com.syntaxdownloader.desktop.window.custom.CustomWindow
import com.syntaxdownloader.desktop.window.custom.WindowIcon
import com.syntaxdownloader.desktop.window.custom.rememberWindowController
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.shared.pages.adddownload.AddDownloadComponent
import com.syntaxdownloader.shared.util.ui.icon.MyIcons
import com.syntaxdownloader.shared.util.ui.theme.LocalUiScale
import com.syntaxdownloader.util.compose.resources.myStringResource
import com.syntaxdownloader.util.desktop.screen.applyUiScale

@Composable
fun ShowAddDownloadDialogs(component: DesktopAddDownloadDialogManager) {
    val openedAddDownloadDialogs = component.openedAddDownloadDialogs.collectAsState().value
    for (addDownloadComponent in openedAddDownloadDialogs) {
        key(addDownloadComponent.id) {
            AddDownloadWindow(
                addDownloadComponent = addDownloadComponent,
                onRequestClose = {
                    component.closeAddDownloadDialog(addDownloadComponent.id)
                }
            )
        }
    }
}

@Composable
private fun AddDownloadWindow(
    addDownloadComponent: AddDownloadComponent,
    onRequestClose: () -> Unit,
) {
    val shouldShowWindow by addDownloadComponent.shouldShowWindow.collectAsState()
    if (!shouldShowWindow) return
    val uiScale = LocalUiScale.current
    when (addDownloadComponent) {
        is BaseAddSingleDownloadComponent -> {
            val h = 265.applyUiScale(uiScale)
            val w = 500.applyUiScale(uiScale)
            val size = remember {
                DpSize(
                    height = h.dp,
                    width = w.dp,
                )
            }

            val state = rememberWindowState(
                initialBoundsProvider = WindowBoundsProvider(
                    sizeProvider = WindowSizeProvider.Fixed(
                        size = size
                    ),
                    positionProvider = WindowPositionProvider.AlignedToScreenAvailableBounds(Alignment.Center)
                )
            )
            CustomWindow(
                state = state,
                onCloseRequest = onRequestClose,
                alwaysOnTop = true,
                minSize = DpSize(w.dp, h.dp),
                windowController = rememberWindowController(
                    title = myStringResource(Res.string.add_download),
                ),
            ) {
//                    BringToFront()
                WindowIcon(MyIcons.appIcon)
                AddDownloadPage(addDownloadComponent)
            }
        }

        is DesktopAddMultiDownloadComponent -> {
            val h = 450
            val w = 800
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
                onCloseRequest = onRequestClose,
                alwaysOnTop = true,
                minSize = DpSize(w.dp, h.dp),
                windowController = rememberWindowController(
                    title = myStringResource(Res.string.add_download),
                ),
            ) {
//                    BringToFront()
                WindowIcon(MyIcons.appIcon)
                AddMultiItemPage(addDownloadComponent)
            }
        }
    }
}

//it seems not affect at all
//@Composable
//private fun WindowScope.BringToFront() {
//    LaunchedEffect(Unit) {
//        window.toFront()
//        window.requestFocus()
//    }
//}
