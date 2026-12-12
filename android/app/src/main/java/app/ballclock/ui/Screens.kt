package app.ballclock.ui

import android.text.format.DateUtils
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import app.ballclock.BuildConfig
import app.ballclock.ClockHub
import app.ballclock.R

@Composable
private fun Page(content: @Composable () -> Unit) {
    Column(
        Modifier.fillMaxSize().padding(28.dp),
        verticalArrangement = Arrangement.Center,
        horizontalAlignment = Alignment.CenterHorizontally,
    ) { content() }
}

@Composable
private fun Title(text: String) = Text(text, style = MaterialTheme.typography.headlineMedium, textAlign = TextAlign.Center)

@Composable
private fun Words(text: String) =
    Text(text, Modifier.padding(top = 12.dp, bottom = 24.dp), color = Colours.dim, textAlign = TextAlign.Center)

/** Seven taps on the version open the dev address, for the emulator. */
@Composable
private fun Version(onDev: () -> Unit) {
    var taps by remember { mutableIntStateOf(0) }
    Text(
        stringResource(R.string.version, BuildConfig.VERSION_NAME),
        Modifier.padding(top = 24.dp).clickable(enabled = BuildConfig.DEBUG) {
            if (++taps == 7) {
                taps = 0
                onDev()
            }
        }.padding(8.dp),
        color = Colours.dim,
        style = MaterialTheme.typography.bodySmall,
    )
}

@Composable
fun Welcome(problem: String?, bluetoothOff: Boolean, onFind: () -> Unit, onDev: () -> Unit) = Page {
    Title(stringResource(R.string.welcome_title))
    Words(stringResource(if (problem == null) R.string.welcome_text else R.string.permission_text))
    if (!problem.isNullOrEmpty()) Text(problem, color = Colours.bad, textAlign = TextAlign.Center)
    if (bluetoothOff) Text(stringResource(R.string.bluetooth_off), Modifier.padding(bottom = 8.dp), color = Colours.warn)
    Button(onClick = onFind) { Text(stringResource(R.string.find)) }
    Version(onDev)
}

@Composable
fun BluetoothOff(onTurnOn: () -> Unit, onForget: () -> Unit) = Page {
    Title(stringResource(R.string.bluetooth_off))
    Words(stringResource(R.string.bluetooth_text))
    Button(onClick = onTurnOn) { Text(stringResource(R.string.bluetooth_on)) }
    TextButton(onClick = onForget) { Text(stringResource(R.string.other_clock)) }
}

/** "Touch the button on the clock", with the ring drawn the way the clock has it. */
@Composable
fun Confirm(refused: Boolean, waiting: Boolean, onAgain: () -> Unit, onForget: () -> Unit) = Page {
    val pulse by rememberInfiniteTransition(label = "pulse").animateFloat(
        0.25f, 1f, infiniteRepeatable(tween(700), RepeatMode.Reverse), label = "alpha",
    )
    Canvas(Modifier.size(120.dp)) {
        val centre = Offset(size.width / 2, size.height / 2)
        for (i in 0 until 16) {
            val a = i * Math.PI / 8
            val at = centre + Offset((kotlin.math.cos(a) * size.width * 0.42).toFloat(), (kotlin.math.sin(a) * size.width * 0.42).toFloat())
            drawCircle(Colours.ring, radius = size.width * 0.055f, center = at, alpha = if (waiting) pulse else 0.25f)
        }
    }
    Spacer(Modifier.height(24.dp))
    Title(stringResource(if (refused) R.string.refused_title else R.string.touch_title))
    Words(stringResource(if (refused) R.string.refused_text else R.string.touch_text))
    if (!waiting) Button(onClick = onAgain) { Text(stringResource(R.string.try_again)) }
    TextButton(onClick = onForget) { Text(stringResource(R.string.other_clock)) }
}

@Composable
fun Searching(onForget: () -> Unit, onUpdateAway: Boolean) = Page {
    Title(stringResource(if (onUpdateAway) R.string.out_of_reach else R.string.connecting))
    Words(stringResource(R.string.near_text))
    TextButton(onClick = onForget) { Text(stringResource(R.string.other_clock)) }
}

/** The clock speaks another protocol: one side has to be updated first. */
@Composable
fun Mismatch(clockIsOlder: Boolean, canUpdate: Boolean, onUpdate: () -> Unit) = Page {
    Title(stringResource(if (clockIsOlder) R.string.update_clock else R.string.update_app_title))
    Words(stringResource(if (clockIsOlder) R.string.update_clock_first else R.string.update_app_text))
    if (clockIsOlder && canUpdate) Button(onClick = onUpdate) { Text(stringResource(R.string.update_clock)) }
}

@Composable
fun Updating(update: ClockHub.Update, onClose: () -> Unit, onAgain: () -> Unit) = Page {
    when (update) {
        is ClockHub.Update.Running -> {
            Title(stringResource(R.string.updating, (update.progress * 100).toInt()))
            Words(stringResource(R.string.updating_text))
            LinearProgressIndicator(progress = { update.progress }, Modifier.fillMaxWidth())
        }
        ClockHub.Update.Done -> {
            Title(stringResource(R.string.updated))
            Words(stringResource(R.string.updated_text))
            Button(onClick = onClose) { Text(stringResource(R.string.ok)) }
        }
        is ClockHub.Update.Failed -> {
            Title(stringResource(R.string.not_updated))
            Words(stringResource(R.string.not_updated_text, update.why))
            Button(onClick = onAgain) { Text(stringResource(R.string.try_again)) }
            TextButton(onClick = onClose) { Text(stringResource(R.string.close)) }
        }
    }
}

/** The thin line above the page. */
@Composable
fun StatusLine(state: ClockHub.State, syncedAt: Long, onAbout: () -> Unit) {
    val (colour, text) = when (state) {
        is ClockHub.State.Ready -> Colours.ok to when {
            state.hello.timeSource == "ntp" -> stringResource(R.string.connected_ntp)
            syncedAt > 0 -> stringResource(
                R.string.connected_phone,
                DateUtils.getRelativeTimeSpanString(syncedAt, System.currentTimeMillis(), DateUtils.MINUTE_IN_MILLIS),
            )
            else -> stringResource(R.string.connected)
        }
        ClockHub.State.OutOfReach -> Colours.bad to stringResource(R.string.out_of_reach)
        else -> Colours.warn to stringResource(R.string.connecting)
    }
    Row(Modifier.fillMaxWidth().background(Colours.card).padding(start = 14.dp), verticalAlignment = Alignment.CenterVertically) {
        Canvas(Modifier.size(8.dp)) { drawCircle(colour) }
        Text(text, Modifier.weight(1f).padding(horizontal = 8.dp), color = Colours.dim, style = MaterialTheme.typography.bodySmall)
        Text("⋮", Modifier.clickable(onClick = onAbout).padding(horizontal = 18.dp, vertical = 6.dp))
    }
}

@Composable
fun Banner(text: String, action: String?, onAction: () -> Unit) {
    Row(Modifier.fillMaxWidth().background(Colours.card).padding(horizontal = 14.dp), verticalAlignment = Alignment.CenterVertically) {
        Text(text, Modifier.weight(1f).padding(vertical = 10.dp), color = Colours.accent)
        if (action != null) TextButton(onClick = onAction) { Text(action) }
    }
}

@Composable
fun About(onClose: () -> Unit, onForget: () -> Unit, onDev: () -> Unit) {
    AlertDialog(
        onDismissRequest = onClose,
        title = { Text(stringResource(R.string.app_name)) },
        text = {
            Column {
                Text(stringResource(R.string.about_text), color = Colours.dim)
                Version(onDev)
            }
        },
        confirmButton = { TextButton(onClick = onClose) { Text(stringResource(R.string.close)) } },
        dismissButton = { TextButton(onClick = onForget) { Text(stringResource(R.string.forget)) } },
    )
}

@Composable
fun DevAddress(current: String, onClose: () -> Unit, onSave: (String) -> Unit) {
    var url by remember { mutableStateOf(current) }
    AlertDialog(
        onDismissRequest = onClose,
        title = { Text(stringResource(R.string.dev_title)) },
        text = {
            Column {
                Text(stringResource(R.string.dev_text), color = Colours.dim)
                OutlinedTextField(
                    url, { url = it }, Modifier.fillMaxWidth().padding(top = 12.dp), singleLine = true,
                    keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Uri),
                )
            }
        },
        confirmButton = { TextButton(onClick = { onSave(url.trim()) }) { Text(stringResource(R.string.ok)) } },
        dismissButton = { TextButton(onClick = onClose) { Text(stringResource(R.string.close)) } },
    )
}

@Composable
fun ZoneOffer(rule: String, onNo: () -> Unit, onYes: () -> Unit) {
    AlertDialog(
        onDismissRequest = onNo,
        title = { Text(stringResource(R.string.zone_title)) },
        text = { Text(stringResource(R.string.zone_text, rule)) },
        confirmButton = { TextButton(onClick = onYes) { Text(stringResource(R.string.zone_yes)) } },
        dismissButton = { TextButton(onClick = onNo) { Text(stringResource(R.string.zone_no)) } },
    )
}
