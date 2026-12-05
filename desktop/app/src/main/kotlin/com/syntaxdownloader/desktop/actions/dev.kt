package com.syntaxdownloader.desktop.actions

import com.syntaxdownloader.desktop.AppComponent
import com.syntaxdownloader.desktop.di.Di
import com.syntaxdownloader.desktop.pages.poweractionalert.PowerActionComponent
import com.syntaxdownloader.shared.util.ui.icon.MyIcons
import com.syntaxdownloader.shared.ui.widget.MessageDialogType
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.shared.action.createDummyExceptionAction
import com.syntaxdownloader.shared.action.createDummyMessageAction
import com.syntaxdownloader.util.compose.action.AnAction
import com.syntaxdownloader.util.compose.action.MenuItem
import com.syntaxdownloader.util.compose.action.simpleAction
import com.syntaxdownloader.util.compose.asStringSource
import com.syntaxdownloader.util.desktop.poweraction.PowerActionConfig
import org.koin.core.component.get

private val appComponent = Di.get<AppComponent>()
val dummyMessage = createDummyMessageAction(appComponent)
val dummyException = createDummyExceptionAction()
val shutdown = simpleAction(
    Res.string.shutdown_now.asStringSource(),
    MyIcons.exit,
) {
    appComponent.initiatePowerAction(
        PowerActionConfig(PowerActionConfig.Type.Shutdown, false),
        PowerActionComponent.PowerActionReason.Unknown
    )
}
