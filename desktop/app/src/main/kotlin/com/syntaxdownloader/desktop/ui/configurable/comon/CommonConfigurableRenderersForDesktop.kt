package com.syntaxdownloader.desktop.ui.configurable.comon

import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.BooleanConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.DayOfWeekConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.DnsConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.EnumConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.FileChecksumConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.FloatConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.FolderConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.IntConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.LongConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.PerHostSettingsConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.ToggleableSpeedLimitConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.StringConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.ThemeConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.TimeConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.ProxyConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.SoundConfigurableRenderer
import com.syntaxdownloader.desktop.ui.configurable.comon.renderer.SizeConfigurableRenderer
import com.syntaxdownloader.shared.ui.configurable.CommonConfigurableRenderers

val CommonConfigurableRenderersForDesktop = CommonConfigurableRenderers(
    booleanConfigurableRenderer = BooleanConfigurableRenderer,
    dayOfWeekConfigurableRenderer = DayOfWeekConfigurableRenderer,
    fileChecksumConfigurableRenderer = FileChecksumConfigurableRenderer,
    floatConfigurableRenderer = FloatConfigurableRenderer,
    folderConfigurableRenderer = FolderConfigurableRenderer,
    intConfigurableRenderer = IntConfigurableRenderer,
    longConfigurableRenderer = LongConfigurableRenderer,
    perHostSettingsConfigurableRenderer = PerHostSettingsConfigurableRenderer,
    enumConfigurableRenderer = EnumConfigurableRenderer,
    sizeConfigurableRenderer = SizeConfigurableRenderer,
    toggleableSpeedLimitConfigurableRenderer = ToggleableSpeedLimitConfigurableRenderer,
    stringConfigurableRenderer = StringConfigurableRenderer,
    themeConfigurableRenderer = ThemeConfigurableRenderer,
    timeConfigurableRenderer = TimeConfigurableRenderer,
    proxyConfigurableRenderer = ProxyConfigurableRenderer,
    dnsConfigurableRenderer = DnsConfigurableRenderer,
    soundConfigurableRenderer = SoundConfigurableRenderer,
)
