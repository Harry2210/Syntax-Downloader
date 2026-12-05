package com.syntaxdownloader.shared.util.ui.widget

import androidx.compose.foundation.Image
import com.syntaxdownloader.shared.util.ui.LocalContentAlpha
import com.syntaxdownloader.shared.util.ui.LocalContentColor
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.size
import androidx.compose.runtime.Composable
import androidx.compose.runtime.NonRestartableComposable
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.paint
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.ColorFilter
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.painter.BitmapPainter
import androidx.compose.ui.graphics.painter.Painter
import androidx.compose.ui.graphics.toolingGraphicsLayer
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.rememberVectorPainter
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.role
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import com.syntaxdownloader.util.compose.IconSource

@Composable
@NonRestartableComposable
fun Icon(
    imageVector: ImageVector,
    contentDescription: String?,
    modifier: Modifier = Modifier,
    tint: Color = LocalContentColor.current.copy(alpha = LocalContentAlpha.current)
) {
    Icon(
        painter = rememberVectorPainter(imageVector),
        contentDescription = contentDescription,
        modifier = modifier,
        tint = tint
    )
}

@Composable
@NonRestartableComposable
fun Icon(
    bitmap: ImageBitmap,
    contentDescription: String?,
    modifier: Modifier = Modifier,
    tint: Color = LocalContentColor.current.copy(alpha = LocalContentAlpha.current)
) {
    val painter = remember(bitmap) { BitmapPainter(bitmap) }
    Icon(
        painter = painter,
        contentDescription = contentDescription,
        modifier = modifier,
        tint = tint
    )
}

@Composable
fun Icon(
    painter: Painter,
    contentDescription: String?,
    modifier: Modifier = Modifier,
    tint: Color = LocalContentColor.current.copy(alpha = LocalContentAlpha.current)
) {
    val colorFilter = if (tint == Color.Unspecified) null else ColorFilter.tint(tint)
    val semantics = if (contentDescription != null) {
        Modifier.semantics {
            this.contentDescription = contentDescription
            this.role = Role.Image
        }
    } else {
        Modifier
    }
    Box(
        modifier.toolingGraphicsLayer().defaultSizeFor(painter)
            .paint(
                painter,
                colorFilter = colorFilter,
                contentScale = ContentScale.Fit
            )
            .then(semantics)
    )
}

private fun Modifier.defaultSizeFor(painter: Painter) =
        this.then(
            if (painter.intrinsicSize == Size.Unspecified || painter.intrinsicSize.isInfinite()) {
                DefaultIconSizeModifier
            } else {
                Modifier
            }
        )

private fun Size.isInfinite() = width.isInfinite() && height.isInfinite()

// Default icon size, for icons with no intrinsic size information
private val DefaultIconSizeModifier = Modifier.size(24.dp)

@Composable
fun MyIcon(
    icon: IconSource,
    contentDescription: String?,
    modifier: Modifier = Modifier,
    tint: Color? = null,
) {
    val painter = icon.rememberPainter()
    if (icon.requiredTint) {
        Icon(
            painter = painter,
            contentDescription = contentDescription,
            modifier = modifier,
            tint = tint ?: iconTint(icon).copy(alpha = LocalContentAlpha.current),
        )
    } else {
        Image(
            painter = painter,
            contentDescription = contentDescription,
            modifier = modifier,
        )
    }
}

private fun iconTint(icon: IconSource): Color {
    return when (icon.uri?.substringAfter(':')) {
        "download", "resume", "queueStart", "check", "fast", "speed", "activeCount" ->
            Color(0xFF43B982)
        "pause", "queueStop", "clock", "refresh" ->
            Color(0xFFF0A64A)
        "stop", "remove", "clear", "exit", "close" ->
            Color(0xFFEA6872)
        "settings", "appearance", "language" ->
            Color(0xFFAA7BEA)
        "browserIntegration", "earth", "network", "externalLink", "link", "share" ->
            Color(0xFF55A9E8)
        "folder", "folderFinished", "folderUnfinished", "file", "pictureFile", "musicFile",
        "zipFile", "videoFile", "applicationFile", "documentFile", "otherFile" ->
            Color(0xFFEF9A46)
        else -> Color(0xFF7098E8)
    }
}
