package app.ballclock.ble

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCharacteristic
import android.content.Context
import android.util.Log
import app.ballclock.BuildConfig
import java.io.IOException
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withTimeoutOrNull
import no.nordicsemi.android.ble.BleManager
import no.nordicsemi.android.ble.ConnectionPriorityRequest
import no.nordicsemi.android.ble.PhyRequest
import no.nordicsemi.android.ble.ktx.suspend
import no.nordicsemi.android.ble.observer.ConnectionObserver

/** The Bluetooth connection to one clock. Use once: connect, talk, drop. */
@SuppressLint("MissingPermission")
class ClockLink(context: Context) : BleManager(context), Transport {
    private var request: BluetoothGattCharacteristic? = null
    private var response: BluetoothGattCharacteristic? = null
    private var event: BluetoothGattCharacteristic? = null
    private var firmware: BluetoothGattCharacteristic? = null

    private val assembler = Frames.Assembler()
    @Volatile private var waiting: Pair<Int, CompletableDeferred<Reply>>? = null
    private val oneAtATime = Mutex()
    private var nextId = 0

    /** Event notifications: the code, then what belongs to it. */
    val events = MutableSharedFlow<ByteArray>(extraBufferCapacity = 64)
    /** Completes once the connection is gone. */
    val closed = CompletableDeferred<Unit>()

    init {
        connectionObserver = object : ConnectionObserver {
            override fun onDeviceConnecting(device: BluetoothDevice) {}
            override fun onDeviceConnected(device: BluetoothDevice) {}
            override fun onDeviceFailedToConnect(device: BluetoothDevice, reason: Int) = gone()
            override fun onDeviceReady(device: BluetoothDevice) {}
            override fun onDeviceDisconnecting(device: BluetoothDevice) {}
            override fun onDeviceDisconnected(device: BluetoothDevice, reason: Int) = gone()
        }
    }

    private fun gone() {
        closed.complete(Unit)
        waiting?.second?.completeExceptionally(IOException("disconnected"))
    }

    override fun getMinLogPriority() = if (BuildConfig.DEBUG) Log.DEBUG else Log.WARN
    override fun log(priority: Int, message: String) {
        Log.println(priority, "ClockLink", message)
    }

    override fun isRequiredServiceSupported(gatt: BluetoothGatt): Boolean {
        val service = gatt.getService(Proto.SERVICE) ?: return false
        request = service.getCharacteristic(Proto.RPC_REQ)
        response = service.getCharacteristic(Proto.RPC_RSP)
        event = service.getCharacteristic(Proto.EVENT)
        firmware = service.getCharacteristic(Proto.OTA_DATA)
        return request != null && response != null && event != null && firmware != null
    }

    override fun initialize() {
        requestMtu(Proto.MTU).enqueue()
        setPreferredPhy(PhyRequest.PHY_LE_2M_MASK, PhyRequest.PHY_LE_2M_MASK, PhyRequest.PHY_OPTION_NO_PREFERRED)
            .enqueue()
        // the clock answers only over an encrypted link. Not ensureBond(): on a
        // bonded phone that one removes the bond and pairs anew on every connection
        createBondInsecure().enqueue()
        setNotificationCallback(response).with { _, data -> data.value?.let(::onFrame) }
        enableNotifications(response).enqueue()
        setNotificationCallback(event).with { _, data -> data.value?.let { events.tryEmit(it) } }
        enableNotifications(event).enqueue()
    }

    override fun onServicesInvalidated() {
        request = null
        response = null
        event = null
        firmware = null
    }

    private fun onFrame(frame: ByteArray) {
        val (id, payload) = assembler.feed(frame) ?: return
        val (wanted, answer) = waiting ?: return
        if (id != wanted) return
        val reply = Frames.reply(payload)
        if (reply != null) answer.complete(reply) else answer.completeExceptionally(IOException("bad reply"))
    }

    suspend fun open(device: BluetoothDevice) {
        connect(device).retry(2, 200).useAutoConnect(false).timeout(15_000).suspend()
    }

    fun drop() {
        disconnect().done { close() }.fail { _, _ -> close() }.enqueue()
        gone()
    }

    override suspend fun request(method: String, path: String, body: () -> String, timeoutMs: Long): Reply =
        oneAtATime.withLock {
            val id = nextId++ and 0xff
            val answer = CompletableDeferred<Reply>()
            waiting = id to answer
            try {
                for (frame in Frames.split(id, Frames.request(method, path, body()), mtu)) {
                    writeCharacteristic(request, frame, BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT).suspend()
                }
                withTimeoutOrNull(timeoutMs) { answer.await() } ?: throw IOException("the clock did not answer")
            } finally {
                waiting = null
            }
        }

    /** How many bytes of firmware one write carries, after its offset. */
    val firmwareChunk get() = Frames.valueLength(mtu) - 4

    suspend fun writeFirmware(packet: ByteArray) {
        writeCharacteristic(firmware, packet, BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE).suspend()
    }

    fun hurry(on: Boolean) {
        requestConnectionPriority(
            if (on) ConnectionPriorityRequest.CONNECTION_PRIORITY_HIGH else ConnectionPriorityRequest.CONNECTION_PRIORITY_BALANCED,
        ).enqueue()
    }
}
