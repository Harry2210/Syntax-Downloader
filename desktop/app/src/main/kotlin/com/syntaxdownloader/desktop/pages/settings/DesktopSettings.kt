package com.syntaxdownloader.desktop.pages.settings

import com.syntaxdownloader.desktop.storage.AppSettingsStorage
import com.syntaxdownloader.desktop.ui.configurable.platform.item.FontConfigurable
import com.syntaxdownloader.desktop.utils.renderapi.CustomRenderApi
import com.syntaxdownloader.desktop.utils.renderapi.RenderApi
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.shared.ui.configurable.item.BooleanConfigurable
import com.syntaxdownloader.shared.ui.configurable.item.EnumConfigurable
import com.syntaxdownloader.shared.util.asToggledStringSource
import com.syntaxdownloader.util.compose.asStringSource
import com.syntaxdownloader.util.flow.createMutableStateFlowFromStateFlow
import kotlinx.coroutines.CoroutineScope

object DesktopSettings {
    fun mergeTopBarWithTitleBarConfig(appSettings: AppSettingsStorage): BooleanConfigurable {
        return BooleanConfigurable(
            title = Res.string.settings_compact_top_bar.asStringSource(),
            description = Res.string.settings_compact_top_bar_description.asStringSource(),
            backedBy = appSettings.mergeTopBarWithTitleBar,
            describe = {
                it.asToggledStringSource()
            },
        )
    }

    fun useSystemTray(appSettings: AppSettingsStorage): BooleanConfigurable {
        return BooleanConfigurable(
            title = Res.string.settings_use_system_tray.asStringSource(),
            description = Res.string.settings_use_system_tray_description.asStringSource(),
            backedBy = appSettings.useSystemTray,
            describe = {
                it.asToggledStringSource()
            },
        )
    }

    fun fontConfig(
        fontManager: FontManager,
        scope: CoroutineScope,
    ): FontConfigurable {
        return FontConfigurable(
            title = Res.string.settings_font.asStringSource(),
            description = Res.string.settings_font_description.asStringSource(),
            backedBy = createMutableStateFlowFromStateFlow(
                flow = fontManager.currentFontInfo,
                updater = { font ->
                    fontManager.setFont(font.id)
                },
                scope = scope,
            ),
            possibleValues = fontManager.selectableFonts.value,
            describe = {
                it.name
            }
        )
    }

    fun renderApi(
        customRenderApi: CustomRenderApi,
    ): EnumConfigurable<RenderApi?> {
        return EnumConfigurable(
            title = "Render API".asStringSource(),
            description = "Configures the Render API backend used by the application. A restart is required for the change to take effect.".asStringSource(),
            backedBy = customRenderApi.data,
            possibleValues = buildList {
                add(null)
                addAll(customRenderApi.getSupportedRenderApiForThisPlatform())
            },
            itemTitle = {
                it?.prettyName?.asStringSource()?: Res.string.default.asStringSource()
            }
        )
    }
}
