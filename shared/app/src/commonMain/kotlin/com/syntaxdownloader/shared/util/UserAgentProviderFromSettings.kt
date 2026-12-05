package com.syntaxdownloader.shared.util

import com.syntaxdownloader.shared.storage.appsettings.BaseAppSettingsStorage
import com.syntaxdownloader.downloader.connection.UserAgentProvider

class UserAgentProviderFromSettings(
    private val appSettingsStorage: BaseAppSettingsStorage
) : UserAgentProvider {
    override fun getUserAgent(): String? {
        return appSettingsStorage.userAgent.value.takeIf { it.isNotBlank() }
    }
}
