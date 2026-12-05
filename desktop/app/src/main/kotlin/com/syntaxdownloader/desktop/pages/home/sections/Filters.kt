package com.syntaxdownloader.desktop.pages.home.sections

import com.syntaxdownloader.shared.util.ui.widget.MyIcon
import com.syntaxdownloader.shared.util.ui.icon.MyIcons
import com.syntaxdownloader.shared.util.ui.myColors
import com.syntaxdownloader.shared.util.ui.theme.myTextSizes
import com.syntaxdownloader.shared.ui.widget.MyTextField
import com.syntaxdownloader.shared.util.ui.WithContentAlpha
import androidx.compose.animation.*
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.input.pointer.PointerIcon
import androidx.compose.ui.input.pointer.pointerHoverIcon
import androidx.compose.ui.unit.dp
import com.syntaxdownloader.resources.Res
import com.syntaxdownloader.shared.ui.widget.MyTextFieldIcon
import com.syntaxdownloader.shared.ui.widget.MyTextFieldWithIcons
import com.syntaxdownloader.shared.util.ui.theme.myShapes
import com.syntaxdownloader.shared.util.ui.theme.mySpacings
import com.syntaxdownloader.util.compose.resources.myStringResource

@Composable
fun SearchBox(
    text: String,
    onTextChange: (String) -> Unit,
    textPadding: PaddingValues = PaddingValues(horizontal = 8.dp),
    interactionSource: MutableInteractionSource = remember { MutableInteractionSource() },
    placeholder: String = myStringResource(Res.string.search_in_the_list),
    modifier: Modifier,
) {
    val shape = myShapes.defaultRounded
    val textSize = myTextSizes.base
    MyTextField(
        text = text,
        fontSize = textSize,
        onTextChange = onTextChange,
        shape = shape,
        textPadding = textPadding,
        interactionSource = interactionSource,
        start = {
            WithContentAlpha(
                animateFloatAsState(if (text.isBlank()) 0.9f else 1f).value
            ) {
                MyIcon(
                    MyIcons.search,
                    myStringResource(Res.string.search),
                    Modifier
                        .padding(start = 8.dp)
                        .size(mySpacings.iconSize)
                )
            }
        },
        end = {
            AnimatedVisibility(text.isNotBlank()) {
                MyTextFieldIcon(
                    icon = MyIcons.clear,
                    enabled = true,
                    contentDescription = myStringResource(Res.string.clear),
                    onClick = {
                        onTextChange("")
                    }
                )
            }
        },
        modifier = modifier,
        placeholder = placeholder
    )
}
