package app.ballclock.ui

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.os.ParcelUuid
import android.util.Log
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import app.ballclock.R
import app.ballclock.ble.Proto
import kotlinx.coroutines.delay

private const val TAG = "Finder"

/** A clock within reach; `known` when the phone already has it, on the air or not. */
private data class Found(val device: BluetoothDevice, val rssi: Int?, val known: Boolean)

/**
 * The clocks around: those advertising, and those the phone is already paired
 * or connected with, which may not show in a scan.
 */
@SuppressLint("MissingPermission")
@Composable
fun Finder(onPick: (BluetoothDevice) -> Unit, onCancel: () -> Unit) {
    val context = LocalContext.current
    val found = remember { mutableStateMapOf<String, Found>() }
    var long by remember { mutableStateOf(false) }
    var broken by remember { mutableStateOf(false) }

    DisposableEffect(Unit) {
        for (device in already(context)) found[device.address] = Found(device, null, true)
        val scanner = context.getSystemService(BluetoothManager::class.java)?.adapter?.bluetoothLeScanner
        val callback = object : ScanCallback() {
            override fun onScanResult(callbackType: Int, result: ScanResult) {
                val record = result.scanRecord ?: return
                val ours = record.serviceUuids?.contains(ParcelUuid(Proto.SERVICE)) == true ||
                    record.deviceName == Proto.NAME
                if (!ours) return
                val address = result.device.address
                if (address !in found) Log.i(TAG, "a clock on the air, ${result.rssi} dBm")
                found[address] = Found(result.device, result.rssi, found[address]?.known == true)
            }

            override fun onScanFailed(errorCode: Int) {
                Log.w(TAG, "scan failed: $errorCode")
                broken = true
            }
        }
        // everything is listened to and sorted here: some phones filter badly
        val settings = ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build()
        runCatching { scanner?.startScan(null, settings, callback) }.onFailure {
            Log.w(TAG, "cannot scan: $it")
            broken = true
        }
        onDispose { runCatching { scanner?.stopScan(callback) } }
    }
    LaunchedEffect(Unit) {
        delay(10_000)
        long = true
    }

    Column(
        Modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(28.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Text(stringResource(R.string.looking), style = MaterialTheme.typography.headlineMedium)
        LinearProgressIndicator(Modifier.fillMaxWidth().padding(vertical = 20.dp))
        for (clock in found.values.sortedByDescending { it.rssi ?: Int.MIN_VALUE }) {
            Column(
                Modifier.fillMaxWidth().padding(bottom = 10.dp).clip(RoundedCornerShape(14.dp))
                    .background(Colours.card).clickable { onPick(clock.device) }.padding(18.dp),
            ) {
                Text(stringResource(R.string.clock_item, clock.device.address.takeLast(5)), style = MaterialTheme.typography.titleLarge)
                Text(
                    when {
                        clock.rssi == null -> stringResource(R.string.clock_known)
                        clock.rssi >= -70 -> stringResource(R.string.clock_near)
                        else -> stringResource(R.string.clock_far)
                    },
                    color = Colours.dim,
                )
            }
        }
        if (broken) Text(stringResource(R.string.scan_broken), color = Colours.bad, textAlign = TextAlign.Center)
        if (found.isEmpty() && long) {
            Text(stringResource(R.string.not_found), color = Colours.dim, textAlign = TextAlign.Center)
        }
        TextButton(onClick = onCancel) { Text(stringResource(R.string.close)) }
    }
}

/** Clocks this phone is paired or connected with already. */
@SuppressLint("MissingPermission")
private fun already(context: Context): List<BluetoothDevice> = runCatching {
    val manager = context.getSystemService(BluetoothManager::class.java)
    (manager.adapter.bondedDevices + manager.getConnectedDevices(BluetoothProfile.GATT))
        .filter { it.name == Proto.NAME }.distinctBy { it.address }
}.getOrDefault(emptyList())
