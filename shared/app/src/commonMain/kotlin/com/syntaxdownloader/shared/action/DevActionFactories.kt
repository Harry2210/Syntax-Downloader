package com.syntaxdownloader.shared.action

import com.syntaxdownloader.shared.pagemanager.NotificationSender
import com.syntaxdownloader.shared.ui.widget.MessageDialogType
import com.syntaxdownloader.shared.util.ui.icon.MyIcons
import com.syntaxdownloader.util.compose.action.AnAction
import com.syntaxdownloader.util.compose.action.MenuItem
import com.syntaxdownloader.util.compose.action.simpleAction
import com.syntaxdownloader.util.compose.asStringSource


fun createDummyExceptionAction(): AnAction {
    return simpleAction(
        "Dummy Exception".asStringSource(),
        MyIcons.info
    ) {
        error("This is a dummy exception that is thrown by developer")
    }
}

fun createDummyMessageAction(
    notificationSender: NotificationSender,
): MenuItem.SubMenu {
    return MenuItem.SubMenu(
        title = "Show Dialog Message".asStringSource(),
        icon = MyIcons.info,
        items = listOf(
            MessageDialogType.Info,
            MessageDialogType.Error,
            MessageDialogType.Warning,
            MessageDialogType.Success,
        ).map {
            createDummyMessage(it, notificationSender)
        }
    )
}

private fun createDummyMessage(
    type: MessageDialogType,
    notificationSender: NotificationSender,
): AnAction {
    return simpleAction(
        "$type Message".asStringSource(),
        MyIcons.info,
    ) {
        notificationSender.sendDialogNotification(
            type = type,
            title = "Dummy Message".asStringSource(),
            description = "This is a test message".asStringSource()
        )
    }
}
