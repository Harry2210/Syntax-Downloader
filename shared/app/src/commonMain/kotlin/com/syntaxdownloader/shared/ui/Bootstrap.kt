package com.syntaxdownloader.shared.ui

import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import com.syntaxdownloader.shared.repository.BaseAppRepository
import com.syntaxdownloader.shared.storage.appsettings.BaseAppSettingsStorage
import com.syntaxdownloader.shared.ui.configurable.ConfigurableRendererRegistry
import com.syntaxdownloader.shared.ui.configurable.LocalConfigurationRendererRegistry
import com.syntaxdownloader.shared.util.LocalUseRelativeDateTime
import com.syntaxdownloader.shared.util.ProvideSizeAndSpeedUnit
import com.syntaxdownloader.util.compose.IIconResolver
import com.syntaxdownloader.util.compose.LocalIconFromUriResolver


@Composable
fun ProvideCommonSettings(
    appSettings: BaseAppSettingsStorage,
    iconProvider: IIconResolver,
    configurableRendererRegistry: ConfigurableRendererRegistry,
    content: @Composable () -> Unit,
) {
    val useNativeDateTime by appSettings.useRelativeDateTime.collectAsState()
    CompositionLocalProvider(
        LocalUseRelativeDateTime provides useNativeDateTime,
        LocalIconFromUriResolver provides iconProvider,
        LocalConfigurationRendererRegistry provides configurableRendererRegistry,
    ) {
        content()
    }
}

@Composable
fun ProvideSizeUnits(
    appRepository: BaseAppRepository,
    content: @Composable () -> Unit,
) {
    ProvideSizeAndSpeedUnit(
        sizeUnitConfig = appRepository.sizeUnit.collectAsState().value,
        speedUnitConfig = appRepository.speedUnit.collectAsState().value,
        content = content
    )
}
