package com.syntaxdownloader.desktop.pages.settings

import com.syntaxdownloader.desktop.window.custom.CustomWindow
import com.syntaxdownloader.shared.util.mvi.HandleEffects
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.ui.Alignment
import androidx.compose.ui.window.WindowPlacement
import androidx.compose.ui.window.v2.WindowBoundsProvider
import androidx.compose.ui.window.v2.WindowPositionProvider
import androidx.compose.ui.window.v2.WindowSizeProvider
import androidx.compose.ui.window.v2.rememberWindowState
import com.syntaxdownloader.desktop.AppComponent
import com.syntaxdownloader.desktop.window.custom.isMinimizedOrNull
import com.syntaxdownloader.desktop.window.custom.placementOrNull
import com.syntaxdownloader.desktop.window.custom.sizeOrNull
import com.syntaxdownloader.desktop.window.custom.rememberWindowController
import com.syntaxdownloader.shared.settings.BaseSettingsComponent
import com.syntaxdownloader.shared.util.rememberChild
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.util.compose.resources.myStringResource

@Composable
fun SettingWindow(
    appComponent: AppComponent,
) {
    appComponent.showSettingSlot.rememberChild()?.let {
        SettingWindow(it, appComponent::closeSettings)
    }
}

@Composable
private fun SettingWindow(
    settingsComponent: DesktopSettingsComponent,
    onRequestCloseWindow: () -> Unit,
) {
    val windowState = rememberWindowState(
        initialBoundsProvider = WindowBoundsProvider(
            sizeProvider = WindowSizeProvider.Fixed(
                size = settingsComponent.windowSize.value,
            ),
            positionProvider = WindowPositionProvider.AlignedToScreenAvailableBounds(Alignment.Center)
        )
    )
    LaunchedEffect(windowState.sizeOrNull) {
        if (windowState.isMinimizedOrNull == false && windowState.placementOrNull == WindowPlacement.Floating) {
            windowState.sizeOrNull?.let {
                settingsComponent.setWindowSize(it)
            }
        }
    }
    CustomWindow(
        state = windowState,
        onCloseRequest = {
            onRequestCloseWindow()
        },
        windowController = rememberWindowController(
            title = myStringResource(Res.string.settings),
        ),
    ) {
        HandleEffects(settingsComponent) {
            when (it) {
                is BaseSettingsComponent.Effects.Platform -> {
                    when (it as DesktopSettingsComponent.Effects) {
                        DesktopSettingsComponent.Effects.BringToFront -> {
                            windowState.requestMinimized(false)
                            window.toFront()
                        }
                    }
                }
            }
        }
//        Spacer(Modifier.fillMaxWidth().height(1.dp).background(myColors.surface))
        SettingsPage(settingsComponent, onRequestCloseWindow)
    }
}
