package com.syntaxdownloader.desktop.pages.about

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import com.syntaxdownloader.shared.util.AppVersion
import com.syntaxdownloader.shared.util.ui.myColors
import com.syntaxdownloader.shared.util.ui.theme.myTextSizes
import com.syntaxdownloader.shared.ui.widget.Text
import androidx.compose.ui.unit.dp

@Composable
fun AboutPage() {
    val version = AppVersion.get()
    Column(
        modifier = Modifier
            .fillMaxSize()
            .padding(24.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.Center,
    ) {
        Text(
            text = "Version ${version.major}.${version.minor}.${version.patch}",
            fontSize = myTextSizes.lg,
            color = myColors.onBackground.copy(alpha = 0.7f),
        )
        Spacer(Modifier.height(12.dp))
        Text(
            text = "A fast, easy-to-use app for managing your downloads.",
            color = myColors.onBackground.copy(alpha = 0.8f),
        )
    }
}
