package com.syntaxdownloader.desktop.pages.queue

import androidx.compose.runtime.Composable
import androidx.compose.ui.window.v2.rememberWindowState
import com.syntaxdownloader.desktop.AppComponent
import com.syntaxdownloader.desktop.window.custom.CustomWindow
import com.syntaxdownloader.desktop.window.custom.rememberWindowController
import com.syntaxdownloader.shared.util.mvi.HandleEffects
import com.syntaxdownloader.shared.util.rememberChild
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.util.compose.resources.myStringResource

@Composable
fun QueuesWindow(appComponent: AppComponent) {
    appComponent.showQueuesSlot.rememberChild()?.let {
        QueuesWindow(it)
    }
}


@Composable
private fun QueuesWindow(queuesComponent: QueuesComponent) {
    val state = rememberWindowState()
    CustomWindow(
        state = state,
        onCloseRequest = queuesComponent.close,
        windowController = rememberWindowController(
            title = myStringResource(Res.string.queues),
        ),
    ) {
        HandleEffects(queuesComponent) {
            if (it == QueuesComponentEffects.ToFront) {
                state.requestMinimized(false)
                window.toFront()
            }
        }
        QueuePage(queuesComponent)
    }
}
