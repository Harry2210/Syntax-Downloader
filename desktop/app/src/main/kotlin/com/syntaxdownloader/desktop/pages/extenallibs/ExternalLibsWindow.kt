package com.syntaxdownloader.desktop.pages.extenallibs

import com.syntaxdownloader.desktop.AppComponent
import com.syntaxdownloader.desktop.window.custom.CustomWindow
import com.syntaxdownloader.desktop.window.custom.rememberWindowController
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.ui.unit.DpSize
import androidx.compose.ui.unit.dp
import androidx.compose.ui.window.v2.WindowBoundsProvider
import androidx.compose.ui.window.v2.WindowSizeProvider
import androidx.compose.ui.window.v2.rememberWindowState
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.shared.util.ui.theme.LocalUiScale
import com.syntaxdownloader.util.compose.resources.myStringResource
import com.syntaxdownloader.util.desktop.screen.applyUiScale

@Composable
fun ShowOpenSourceLibraries(appComponent: AppComponent) {
    ShowOpenSourceLibraries(
        visible = appComponent.showOpenSourceLibraries.collectAsState().value,
        onRequestClose = {
            appComponent.closeOpenSourceLibraries()
        }
    )
}

@Composable
fun ShowOpenSourceLibraries(
    visible: Boolean,
    onRequestClose: () -> Unit,
) {
    if (!visible) return
    CustomWindow(
        onCloseRequest = onRequestClose,
        state = rememberWindowState(
            initialBoundsProvider = WindowBoundsProvider(
                sizeProvider = WindowSizeProvider.Fixed(
                    size = DpSize(650.dp, 400.dp)
                        .applyUiScale(LocalUiScale.current)
                ),
            )
        ),
        windowController = rememberWindowController(
            title = myStringResource(Res.string.open_source_software_used_in_this_app),
        ),
    ) {
        ExternalLibsPage()
    }
}