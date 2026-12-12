package app.ballclock.companion

import android.Manifest
import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.le.ScanFilter
import android.bluetooth.le.ScanResult
import android.companion.AssociationRequest
import android.companion.BluetoothLeDeviceFilter
import android.companion.CompanionDeviceManager
import android.content.Context
import android.content.Intent
import android.content.IntentSender
import android.os.Build
import android.os.ParcelUuid
import android.os.Parcelable
import android.util.Log
import app.ballclock.ble.Proto

/** Finding the clock with the system's own dialog, and watching for it after. */
object Pairing {
    /** What the app must be granted before it looks. */
    val permissions: Array<String> =
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) arrayOf(Manifest.permission.BLUETOOTH_CONNECT)
        else arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)

    fun find(context: Context, show: (IntentSender) -> Unit, failed: (String) -> Unit) {
        val filter = BluetoothLeDeviceFilter.Builder()
            .setScanFilter(ScanFilter.Builder().setServiceUuid(ParcelUuid(Proto.SERVICE)).build())
            .build()
        val request = AssociationRequest.Builder().addDeviceFilter(filter).setSingleDevice(false).build()
        val callback = object : CompanionDeviceManager.Callback() {
            @Deprecated("Called on every version: onAssociationPending leads here")
            override fun onDeviceFound(chooserLauncher: IntentSender) = show(chooserLauncher)
            override fun onFailure(error: CharSequence?) = failed(error?.toString().orEmpty())
        }
        context.getSystemService(CompanionDeviceManager::class.java).associate(request, callback, null)
    }

    /** The clock picked in the dialog. */
    @Suppress("DEPRECATION")
    fun chosen(data: Intent?): BluetoothDevice? =
        when (val extra = data?.getParcelableExtra<Parcelable>(CompanionDeviceManager.EXTRA_DEVICE)) {
            is ScanResult -> extra.device
            is BluetoothDevice -> extra
            else -> null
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
