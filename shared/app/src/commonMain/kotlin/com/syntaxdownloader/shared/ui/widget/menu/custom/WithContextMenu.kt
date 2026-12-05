package com.syntaxdownloader.shared.ui.widget.menu.custom

import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import com.syntaxdownloader.util.compose.action.MenuItem

@Composable
expect fun WithContextMenu(
    menuProvider: () -> List<MenuItem>,
    modifier: Modifier = Modifier,
    content: @Composable () -> Unit
)
