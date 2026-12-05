package com.syntaxdownloader.desktop.ui.configurable.comon.renderer

import androidx.compose.foundation.layout.padding
import androidx.compose.runtime.Composable
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.desktop.ui.configurable.ConfigTemplate
import com.syntaxdownloader.shared.ui.configurable.ConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.TitleAndDescription
import com.syntaxdownloader.shared.ui.configurable.ConfigurableUiProps
import com.syntaxdownloader.shared.ui.configurable.item.NavigatableConfigurable
import com.syntaxdownloader.shared.ui.widget.ActionButton
import com.syntaxdownloader.util.compose.resources.myStringResource

object PerHostSettingsConfigurableRenderer : ConfigurableRenderer<NavigatableConfigurable> {
    @Composable
    override fun RenderConfigurable(
        configurable: NavigatableConfigurable,
        configurableUiProps: ConfigurableUiProps
    ) {
        RenderPerHostSettingsConfigurable(
            cfg = configurable,
            configurableUiProps = configurableUiProps,
            onRequestOpenConfigWindow = configurable.onRequestNavigate,
        )
    }

    @Composable
    private fun RenderPerHostSettingsConfigurable(
        cfg: NavigatableConfigurable,
        configurableUiProps: ConfigurableUiProps,
        onRequestOpenConfigWindow: () -> Unit
    ) {
//    val value by cfg.stateFlow.collectAsState()
//    val setValue = cfg::set
//    val enabled = isConfigEnabled()

        ConfigTemplate(
            modifier = configurableUiProps.modifier.padding(configurableUiProps.itemPaddingValues),
            title = {
                TitleAndDescription(cfg)
            },
            value = {
                ActionButton(
                    myStringResource(Res.string.change),
                    onClick = onRequestOpenConfigWindow,
                )
            },
        )
    }

}
