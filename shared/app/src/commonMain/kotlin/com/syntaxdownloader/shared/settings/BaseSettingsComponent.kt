package com.syntaxdownloader.shared.settings

import com.syntaxdownloader.shared.ui.configurable.ConfigurableGroup
import com.syntaxdownloader.shared.util.BaseComponent
import com.syntaxdownloader.shared.util.mvi.ContainsEffects
import com.syntaxdownloader.shared.util.mvi.supportEffects
import com.arkivanov.decompose.ComponentContext
import kotlinx.coroutines.flow.StateFlow

abstract class BaseSettingsComponent(
    context: ComponentContext
) : BaseComponent(
    context
),
    ContainsEffects<BaseSettingsComponent.Effects> by supportEffects() {
    abstract val configurables: StateFlow<List<ConfigurableGroup>>

    sealed interface Effects {
        interface Platform : Effects
    }
}
