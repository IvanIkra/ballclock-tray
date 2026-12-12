package app.ballclock.companion

import android.Manifest
import android.annotation.SuppressLint
import android.bluetooth.le.ScanFilter
import android.companion.AssociationRequest
import android.companion.BluetoothLeDeviceFilter
import android.companion.CompanionDeviceManager
import android.content.Context
import android.content.IntentSender
import android.os.Build
import android.util.Log

/** Telling the system which clock is ours, so it can wake the app when it is near. */
object Pairing {
    /** What the app must be granted before it looks for the clock. */
    val permissions: Array<String> =
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
        } else {
            arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
        }

    /**
     * Asks to link the chosen clock to the app. The clock works without this;
     * only the time check with the app closed needs it, so failing is fine.
     */
    fun associate(context: Context, address: String, show: (IntentSender) -> Unit) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.S) return
        val filter = BluetoothLeDeviceFilter.Builder()
            .setScanFilter(ScanFilter.Builder().setDeviceAddress(address).build())
            .build()
        val request = AssociationRequest.Builder().addDeviceFilter(filter).setSingleDevice(true).build()
        val callback = object : CompanionDeviceManager.Callback() {
            @Deprecated("Called on every version: onAssociationPending leads here")
            override fun onDeviceFound(chooserLauncher: IntentSender) = show(chooserLauncher)
            override fun onFailure(error: CharSequence?) {
                Log.w("Pairing", "not linked: $error")
            }
        }
        runCatching {
            context.getSystemService(CompanionDeviceManager::class.java).associate(request, callback, null)
        }.onFailure { Log.w("Pairing", "not linked: $it") }
    }

    /** From Android 12 on, the system wakes the app when the clock is near. */
    @Suppress("DEPRECATION")
    @SuppressLint("MissingPermission")
    fun watch(context: Context, address: String) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.S) return
        runCatching {
            context.getSystemService(CompanionDeviceManager::class.java).startObservingDevicePresence(address)
        }.onFailure { Log.w("Pairing", "cannot watch for the clock: $it") }
    }

    @Suppress("DEPRECATION")
    fun drop(context: Context, address: String) {
        val manager = context.getSystemService(CompanionDeviceManager::class.java) ?: return
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) runCatching { manager.stopObservingDevicePresence(address) }
        runCatching { manager.disassociate(address) }
    }
}
