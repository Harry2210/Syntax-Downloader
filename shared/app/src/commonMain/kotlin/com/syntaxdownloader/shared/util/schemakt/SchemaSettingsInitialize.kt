package com.syntaxdownloader.shared.util.schemakt

import io.github.amir1376.schemakt.Schema

fun Schema.Companion.initializeForSDM() {
    Schema.Settings.defaultStrict = false
}