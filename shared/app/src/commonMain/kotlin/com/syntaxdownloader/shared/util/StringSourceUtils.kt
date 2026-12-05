package com.syntaxdownloader.shared.util

import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.util.compose.asStringSource

val EmptyStringSource = "".asStringSource()

fun Boolean.asToggledStringSource() = when (this) {
    true -> Res.string.enabled
    false -> Res.string.disabled
}.asStringSource()
