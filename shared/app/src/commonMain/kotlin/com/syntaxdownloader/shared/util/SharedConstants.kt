package com.syntaxdownloader.shared.util

import com.syntaxdownloader.shared.BuildConfig
import com.syntaxdownloader.shared.util.BaseConstants
import com.syntaxdownloader.shared.util.BrowserIntegrationModel
import com.syntaxdownloader.shared.util.BrowserType

object SharedConstants : BaseConstants {
    override val appName: String = BuildConfig.APP_NAME
    override val appDisplayName: String = BuildConfig.APP_DISPLAY_NAME
    override val packageName: String = BuildConfig.PACKAGE_NAME
    override val dataDirName: String = BuildConfig.DATA_DIR_NAME
    override val projectWebsite: String = BuildConfig.PROJECT_WEBSITE
    override val projectTranslations: String = BuildConfig.PROJECT_TRANSLATIONS
    override val projectSourceCode: String = BuildConfig.PROJECT_SOURCE_CODE
    override val donateLink: String = BuildConfig.DONATE_LINK
    override val projectGithubOwner: String = BuildConfig.PROJECT_GITHUB_OWNER
    override val projectGithubRepo: String = BuildConfig.PROJECT_GITHUB_REPO
    override val browserIntegrations: List<BrowserIntegrationModel> = listOf(
        BrowserIntegrationModel(
            BrowserType.Firefox, BuildConfig.INTEGRATION_FIREFOX_LINK
        ),
        BrowserIntegrationModel(
            BrowserType.Chrome, BuildConfig.INTEGRATION_CHROME_LINK
        ),
        BrowserIntegrationModel(
            BrowserType.Edge,
            "https://microsoftedge.microsoft.com/addons/detail/syntax-downloader/jaklgbecoeeeapglckfcidkenmmfhhpk"
        ),
        BrowserIntegrationModel(
            BrowserType.Opera, BuildConfig.INTEGRATION_CHROME_LINK
        ),
    )
    override val telegramChannelUrl: String = BuildConfig.TELEGRAM_CHANNEL
    override val telegramGroupUrl: String = BuildConfig.TELEGRAM_GROUP
    override val firefoxExtensionId: String = BuildConfig.INTEGRATION_FIREFOX_EXTENSION_ID
    override val chromeExtensionOrigin: String = BuildConfig.INTEGRATION_CHROME_EXTENSION_ID
    override val edgeExtensionOrigin: String = BuildConfig.INTEGRATION_EDGE_EXTENSION_ID
    override val updateGistId: String = BuildConfig.UPDATE_GIST_ID
}
