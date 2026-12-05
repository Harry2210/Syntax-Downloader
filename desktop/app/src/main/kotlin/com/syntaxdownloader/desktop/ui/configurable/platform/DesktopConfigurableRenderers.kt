package com.syntaxdownloader.desktop.ui.configurable.platform

import com.syntaxdownloader.desktop.ui.configurable.platform.item.FontConfigurable
import com.syntaxdownloader.shared.ui.configurable.item.ProxyConfigurable
import com.syntaxdownloader.desktop.ui.configurable.platform.renderer.FontConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.ProxyConfigurableRenderer
import com.syntaxdownloader.shared.ui.configurable.Configurable
import com.syntaxdownloader.shared.ui.configurable.ConfigurableRenderer
import com.syntaxdownloader.shared.ui.configurable.ContainsConfigurableRenderers

data class DesktopConfigurableRenderers(
    val fontConfigurableRenderer: ConfigurableRenderer<FontConfigurable>,
) : ContainsConfigurableRenderers {
    override fun getAllRenderers(): Map<Configurable.Key, ConfigurableRenderer<*>> {
        return mapOf(
            FontConfigurable.Key to fontConfigurableRenderer,
        )
    }
}

val PlatformConfigurableRenderersForDesktop = DesktopConfigurableRenderers(
    fontConfigurableRenderer = FontConfigurableRenderer,
)
