package app.ballclock.ui

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

/** The colours of the settings page, so moving into it goes unnoticed. */
object Colours {
    val background = Color(0xFF16130F)
    val card = Color(0xFF211D18)
    val text = Color(0xFFF3EDE4)
    val dim = Color(0xA6F3EDE4)
    val accent = Color(0xFFF0A848)
    val onAccent = Color(0xFF1B1408)
    val ok = Color(0xFF5BC27A)
    val warn = Color(0xFFE9B44C)
    val bad = Color(0xFFE5604F)
    val ring = Color(0xFF288CFF)
}

private val scheme = darkColorScheme(
    primary = Colours.accent,
    onPrimary = Colours.onAccent,
    secondary = Colours.accent,
    background = Colours.background,
    onBackground = Colours.text,
    surface = Colours.background,
    onSurface = Colours.text,
    surfaceVariant = Colours.card,
    onSurfaceVariant = Colours.dim,
    surfaceContainer = Colours.card,
    surfaceContainerHigh = Colours.card,
    error = Colours.bad,
)

@Composable
fun BallClockTheme(content: @Composable () -> Unit) = MaterialTheme(colorScheme = scheme, content = content)
