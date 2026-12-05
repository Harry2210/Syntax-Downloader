package com.syntaxdownloader.resources.icons

import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.path
import androidx.compose.ui.unit.dp

val SDMIcons.AppIcon: ImageVector
    get() {
        if (_AppIcon != null) return _AppIcon!!

        _AppIcon = ImageVector.Builder(
            name = "AppIcon",
            defaultWidth = 48.dp,
            defaultHeight = 48.dp,
            viewportWidth = 512f,
            viewportHeight = 512f
        ).apply {
            path(
                fill = Brush.linearGradient(
                    colors = listOf(Color(0xFF00DDF2), Color(0xFF9B43F5), Color(0xFFFF4778)),
                    start = Offset(0f, 256f),
                    end = Offset(512f, 256f)
                )
            ) {
                moveTo(76f, 4f)
                horizontalLineTo(436f)
                curveTo(476f, 4f, 508f, 36f, 508f, 76f)
                verticalLineTo(436f)
                curveTo(508f, 476f, 476f, 508f, 436f, 508f)
                horizontalLineTo(76f)
                curveTo(36f, 508f, 4f, 476f, 4f, 436f)
                verticalLineTo(76f)
                curveTo(4f, 36f, 36f, 4f, 76f, 4f)
                close()
            }
            path(fill = SolidColor(Color(0xFF101018))) {
                moveTo(78f, 12f)
                horizontalLineTo(434f)
                curveTo(471f, 12f, 500f, 41f, 500f, 78f)
                verticalLineTo(434f)
                curveTo(500f, 471f, 471f, 500f, 434f, 500f)
                horizontalLineTo(78f)
                curveTo(41f, 500f, 12f, 471f, 12f, 434f)
                verticalLineTo(78f)
                curveTo(12f, 41f, 41f, 12f, 78f, 12f)
                close()
            }
            path(
                fill = Brush.radialGradient(
                    colors = listOf(Color(0x5531D7FF), Color.Transparent),
                    center = Offset(170f, 230f),
                    radius = 150f
                )
            ) {
                moveTo(300f, 230f)
                curveTo(300f, 302f, 242f, 360f, 170f, 360f)
                curveTo(98f, 360f, 40f, 302f, 40f, 230f)
                curveTo(40f, 158f, 98f, 100f, 170f, 100f)
                curveTo(242f, 100f, 300f, 158f, 300f, 230f)
                close()
            }
            path(
                fill = Brush.radialGradient(
                    colors = listOf(Color(0x55F34BCB), Color.Transparent),
                    center = Offset(350f, 235f),
                    radius = 150f
                )
            ) {
                moveTo(480f, 235f)
                curveTo(480f, 307f, 422f, 365f, 350f, 365f)
                curveTo(278f, 365f, 220f, 307f, 220f, 235f)
                curveTo(220f, 163f, 278f, 105f, 350f, 105f)
                curveTo(422f, 105f, 480f, 163f, 480f, 235f)
                close()
            }
            path(
                fill = Brush.linearGradient(
                    colors = listOf(
                        Color(0xFF00CCF5),
                        Color(0xFF27DDAA),
                        Color(0xFFEC4CC7),
                        Color(0xFFFF7735)
                    ),
                    start = Offset(120f, 0f),
                    end = Offset(400f, 0f)
                )
            ) {
                moveTo(200f, 78f)
                curveTo(200f, 61f, 213f, 48f, 230f, 48f)
                horizontalLineTo(282f)
                curveTo(299f, 48f, 312f, 61f, 312f, 78f)
                verticalLineTo(232f)
                horizontalLineTo(382f)
                curveTo(397f, 232f, 403f, 250f, 392f, 261f)
                lineTo(269f, 354f)
                curveTo(261f, 361f, 251f, 361f, 243f, 354f)
                lineTo(120f, 261f)
                curveTo(109f, 250f, 115f, 232f, 130f, 232f)
                horizontalLineTo(200f)
                close()
            }
            path(
                fill = Brush.linearGradient(
                    colors = listOf(Color(0xFFD8FFFF), Color(0x80FFFFFF)),
                    start = Offset(256f, 70f),
                    end = Offset(256f, 350f)
                ),
                fillAlpha = 0.7f
            ) {
                moveTo(254f, 66f)
                horizontalLineTo(258f)
                verticalLineTo(350f)
                horizontalLineTo(254f)
                close()
            }
            path(fill = SolidColor(Color(0xFFE9FFFF))) {
                moveTo(268f, 202f)
                curveTo(268f, 208.6f, 262.6f, 214f, 256f, 214f)
                curveTo(249.4f, 214f, 244f, 208.6f, 244f, 202f)
                curveTo(244f, 195.4f, 249.4f, 190f, 256f, 190f)
                curveTo(262.6f, 190f, 268f, 195.4f, 268f, 202f)
                close()
            }
            path(fill = SolidColor(Color(0xFF080812)), fillAlpha = 0.45f) {
                moveTo(422f, 399f)
                curveTo(422f, 427f, 348f, 450f, 256f, 450f)
                curveTo(164f, 450f, 90f, 427f, 90f, 399f)
                curveTo(90f, 371f, 164f, 348f, 256f, 348f)
                curveTo(348f, 348f, 422f, 371f, 422f, 399f)
                close()
            }
            path(
                fill = Brush.linearGradient(
                    colors = listOf(
                        Color(0xFF00DDF4),
                        Color(0xFF16D5C2),
                        Color(0xFFE945A4),
                        Color(0xFFFF7937)
                    ),
                    start = Offset(100f, 0f),
                    end = Offset(414f, 0f)
                )
            ) {
                moveTo(130f, 371f)
                curveTo(155f, 344f, 190f, 341f, 216f, 361f)
                curveTo(240f, 380f, 272f, 380f, 296f, 361f)
                curveTo(322f, 341f, 357f, 344f, 382f, 371f)
                curveTo(408f, 398f, 388f, 430f, 354f, 434f)
                horizontalLineTo(158f)
                curveTo(124f, 430f, 104f, 398f, 130f, 371f)
                close()
            }
        }.build()

        return _AppIcon!!
    }

@Suppress("ObjectPropertyName")
private var _AppIcon: ImageVector? = null
