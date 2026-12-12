package app.ballclock

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.content.Context
import android.os.Build
import android.util.Log
import androidx.core.content.edit
import app.ballclock.ble.ClockLink
import app.ballclock.ble.Proto
import app.ballclock.ble.Reply
import app.ballclock.ble.Transport
import app.ballclock.http.HttpTransport
import app.ballclock.ota.FirmwareUpdate
import app.ballclock.time.TimeSync
import java.io.IOException
import java.net.URLEncoder
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.asSharedFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch
import kotlinx.coroutines.withTimeoutOrNull
import org.json.JSONObject

/**
 * The one connection to the clock, shared by the screens and the background
 * time check. It lives while somebody holds it (acquire/release) and reconnects
 * by itself. Used from the main thread only.
 */
@SuppressLint("MissingPermission", "StaticFieldLeak")
object ClockHub {
    sealed interface State {
        data object Connecting : State
        data object OutOfReach : State
        data class NeedsPairing(val hello: Hello) : State
        data class Ready(val hello: Hello) : State
    }

    sealed interface Update {
        data class Running(val progress: Float) : Update
        data object Done : Update
        data class Failed(val why: String) : Update
    }

    private const val TAG = "ClockHub"
    private const val SYNC_AGAIN_MS = 12 * 60 * 60 * 1000L
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private lateinit var app: Context

    private val mutableState = MutableStateFlow<State>(State.Connecting)
    val state = mutableState.asStateFlow()
    private val mutableEvents = MutableSharedFlow<Char>(extraBufferCapacity = 16)
    val events = mutableEvents.asSharedFlow()
    val update = MutableStateFlow<Update?>(null)
    /** When this phone last set the clock's time, ms since the epoch; 0 never. */
    val syncedAt = MutableStateFlow(0L)

    private var holders = 0
    private var visiting = false
    private var loop: Job? = null
    private var link: ClockLink? = null
    private var transport: Transport? = null
    private var failures = 0

    fun init(context: Context) {
        if (::app.isInitialized) return
        app = context.applicationContext
        syncedAt.value = prefs.getLong("syncedAt", 0)
    }

    private val prefs get() = app.getSharedPreferences("clock", Context.MODE_PRIVATE)

    /** The paired clock's Bluetooth address. */
    var address: String?
        get() = prefs.getString("address", null)
        set(value) = prefs.edit { putString("address", value) }

    /** Dev mode: talk HTTP to this address instead of Bluetooth. */
    var devUrl: String?
        get() = prefs.getString("devUrl", null)
        set(value) = prefs.edit { putString("devUrl", value?.ifBlank { null }) }

    val hasClock get() = address != null || devUrl != null

    fun acquire() {
        holders++
        start()
    }

    fun release() {
        if (holders > 0) holders--
        // a moment's grace: a turned screen or a quick look elsewhere
        scope.launch {
            delay(3000)
            if (holders == 0) stop()
        }
    }

    private fun start() {
        if (loop?.isActive == true || holders == 0 || !hasClock) return
        loop = scope.launch { connectForever() }
    }

    private fun stop() {
        loop?.cancel()
        loop = null
        link?.drop()
        link = null
        transport = null
        mutableState.value = State.Connecting
    }

    /** After the clock or the mode changed. */
    fun restart() {
        stop()
        failures = 0
        start()
    }

    private suspend fun connectForever() {
        var wait = 1000L
        while (true) {
            try {
                val url = devUrl
                if (url != null) talkHttp(url) else talkBluetooth(address ?: return)
                wait = 1000L
            } catch (e: CancellationException) {
                throw e
            } catch (e: Exception) {
                Log.i(TAG, "no connection: $e")
            }
            transport = null
            mutableState.value = State.OutOfReach
            delay(wait)
            wait = minOf(wait * 2, 10_000L)
        }
    }

    private suspend fun hello(t: Transport): Hello {
        val reply = t.request("GET", "/api/hello")
        if (!reply.ok) throw IOException("hello: ${reply.status}")
        return Hello.from(reply)
    }

    private suspend fun talkHttp(url: String) {
        val t = HttpTransport(url)
        greet(t, hello(t))
        while (true) {
            delay(5000)
            hello(t)
        }
    }

    private suspend fun talkBluetooth(address: String) = coroutineScope {
        val device = device(address) ?: throw IOException("Bluetooth is off")
        Log.i(TAG, "connecting, bond state ${device.bondState}")
        val l = ClockLink(app)
        link = l
        val listening = launch {
            l.events.collect { e ->
                val code = e.firstOrNull()?.toInt()?.toChar() ?: return@collect
                if (code != Proto.EVENT_OTA) mutableEvents.tryEmit(code)
            }
        }
        try {
            l.open(device)
            val first = try {
                hello(l)
            } catch (e: IOException) {
                distrustBond(device)
                throw e
            } catch (e: no.nordicsemi.android.ble.exception.RequestFailedException) {
                distrustBond(device)
                throw IOException(e)
            }
            failures = 0
            greet(l, first)
            l.closed.await()
        } finally {
            listening.cancel()
            l.drop()
            if (link === l) link = null
        }
    }

    // After a reset the clock has forgotten the phone while the phone still
    // holds its keys, and nothing works until those go.
    private fun distrustBond(device: BluetoothDevice) {
        if (++failures < 3 || device.bondState != BluetoothDevice.BOND_BONDED) return
        failures = 0
        unbond(device)
    }

    private fun device(address: String): BluetoothDevice? {
        val adapter = app.getSystemService(BluetoothManager::class.java)?.adapter ?: return null
        return if (adapter.isEnabled) adapter.getRemoteDevice(address.uppercase()) else null
    }

    private fun unbond(device: BluetoothDevice) {
        Log.i(TAG, "removing the bond")
        // there is no public call for this
        runCatching { device.javaClass.getMethod("removeBond").invoke(device) }
            .onFailure { Log.w(TAG, "could not remove the bond: $it") }
    }

    private suspend fun greet(t: Transport, hello: Hello) {
        transport = t
        if (!hello.paired) {
            mutableState.value = State.NeedsPairing(hello)
            return
        }
        // in the background only when it is worth waking the clock's time
        val due = !hello.timeValid ||
            (hello.timeSource != "ntp" && System.currentTimeMillis() - syncedAt.value > SYNC_AGAIN_MS)
        if (!visiting || holders > 1 || due) syncTime(t, hello)
        mutableState.value = State.Ready(hello)
    }

    private suspend fun syncTime(t: Transport, hello: Hello, rule: String? = null) {
        if (hello.proto != Proto.PROTO || !TimeSync.send(t, rule)) return
        syncedAt.value = System.currentTimeMillis()
        prefs.edit { putLong("syncedAt", syncedAt.value) }
    }

    /** A request from the page; status 0 when the clock is not there. */
    suspend fun request(method: String, path: String, body: () -> String): Reply {
        val none = Reply(0, "", ByteArray(0))
        val t = transport ?: return none
        val reply = try {
            t.request(method, path, body)
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            Log.i(TAG, "$method $path: $e")
            return none
        }
        if (reply.status == 401) (state.value as? State.Ready)?.let { mutableState.value = State.NeedsPairing(it.hello) }
        return reply
    }

    /** Asks the clock to let this phone in; true once the ring was touched. */
    suspend fun pair(): Boolean {
        val t = transport ?: return false
        return try {
            val name = URLEncoder.encode(Build.MODEL, "UTF-8")
            val reply = t.request("POST", "/api/pair", { "name=$name" }, 35_000)
            if (reply.ok) {
                val hello = hello(t)
                syncTime(t, hello)
                mutableState.value = State.Ready(hello)
                true
            } else {
                // the clock dropped the keys, so the phone does too
                if (reply.status == 403) address?.let { device(it)?.let(::unbond) }
                restart()
                false
            }
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            Log.i(TAG, "pairing: $e")
            restart()
            false
        }
    }

    /** The phone's time zone rule when the clock has another one. */
    suspend fun zoneToOffer(): String? {
        val t = transport ?: return null
        val rule = TimeSync.phoneRule()
        return runCatching { JSONObject(t.request("GET", "/api/state").text()).getString("tz") }
            .getOrNull()?.let { if (it != rule) rule else null }
    }

    suspend fun useZone(rule: String) {
        val t = transport ?: return
        val hello = (state.value as? State.Ready)?.hello ?: return
        runCatching { syncTime(t, hello, rule) }
        mutableEvents.tryEmit(Proto.EVENT_STATE)
    }

    /** The firmware built into the app, if any. */
    fun firmware(): ByteArray? = runCatching { app.assets.open("firmware/firmware.bin").use { it.readBytes() } }.getOrNull()

    fun startUpdate() {
        if (update.value is Update.Running) return
        val image = firmware() ?: return
        val l = link
        if (l == null) {
            update.value = Update.Failed("Updates go over Bluetooth, and the clock is not connected.")
            return
        }
        update.value = Update.Running(0f)
        holders++  // it goes on if the app is left
        scope.launch {
            try {
                FirmwareUpdate.run(l, image) { update.value = Update.Running(it) }
                update.value = Update.Done
            } catch (e: CancellationException) {
                throw e
            } catch (e: Exception) {
                Log.w(TAG, "update: $e")
                update.value = Update.Failed(e.message ?: e.toString())
                restart()
            } finally {
                release()
            }
        }
    }

    /** Takes this phone off the clock's list, if it is there to be asked, and forgets it. */
    suspend fun forget() {
        transport?.let { t ->
            runCatching {
                val phones = JSONObject(t.request("GET", "/api/phones").text()).getJSONArray("phones")
                for (i in 0 until phones.length()) {
                    val p = phones.getJSONObject(i)
                    if (p.getBoolean("current")) {
                        t.request("POST", "/api/phones", { "op=forget&id=" + p.getString("id") })
                    }
                }
            }
        }
        val old = address
        val device = old?.let(::device)
        stop()
        device?.let(::unbond)
        address = null
        devUrl = null
        syncedAt.value = 0
        prefs.edit { clear() }
    }

    /** The phone came near the clock with the app closed: check the time and leave. */
    suspend fun visit() {
        if (holders > 0 || !hasClock) return
        visiting = true
        acquire()
        try {
            withTimeoutOrNull(30_000) { state.first { it is State.Ready || it is State.NeedsPairing } }
        } finally {
            visiting = false
            release()
        }
    }
}
