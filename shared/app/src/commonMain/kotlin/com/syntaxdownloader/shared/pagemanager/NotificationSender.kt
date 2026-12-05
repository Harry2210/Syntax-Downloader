package com.syntaxdownloader.shared.pagemanager

import com.syntaxdownloader.shared.ui.widget.MessageDialogType
import com.syntaxdownloader.shared.ui.widget.NotificationType
import com.syntaxdownloader.util.compose.StringSource

interface NotificationSender {
    fun sendDialogNotification(title: StringSource, description: StringSource, type: MessageDialogType)
    fun sendNotification(tag: Any, title: StringSource, description: StringSource, type: NotificationType)
}
