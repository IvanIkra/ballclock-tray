package app.ballclock.ui

import android.app.Activity
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Bundle
import android.view.ViewGroup
import android.view.WindowManager
import android.webkit.WebView
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.IntentSenderRequest
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.material3.Surface
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.viewinterop.AndroidView
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import app.ballclock.BuildConfig
import app.ballclock.ClockHub
import app.ballclock.R
import app.ballclock.ble.Proto
import app.ballclock.companion.Pairing
import app.ballclock.compareVersions
import kotlinx.coroutines.launch

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        ClockHub.init(this)
        val bars = SystemBarStyle.dark(android.graphics.Color.TRANSPARENT)
        enableEdgeToEdge(statusBarStyle = bars, navigationBarStyle = bars)
        setContent {
            BallClockTheme {
                // the Surface gives every screen the light text colour
                Surface(Modifier.fillMaxSize(), color = Colours.background) {
                    Box(Modifier.safeDrawingPadding().imePadding()) {
                        App(
                            finish = ::finish,
                            keepAwake = { on ->
                                if (on) window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                                else window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                            },
                        )
                    }
                }
            }
        }
    }

    override fun onStart() {
        super.onStart()
        ClockHub.acquire()
    }

    override fun onStop() {
        ClockHub.release()
        super.onStop()
    }
}

@Composable
private fun App(finish: () -> Unit, keepAwake: (Boolean) -> Unit) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val state by ClockHub.state.collectAsStateWithLifecycle()
    val update by ClockHub.update.collectAsStateWithLifecycle()
    val syncedAt by ClockHub.syncedAt.collectAsStateWithLifecycle()

    var known by remember { mutableStateOf(ClockHub.hasClock) }
    var problem by remember { mutableStateOf<String?>(null) }
    var about by remember { mutableStateOf(false) }
    var dev by remember { mutableStateOf(false) }
    var refused by remember { mutableStateOf(false) }
    var asking by remember { mutableStateOf(false) }
    var justPaired by remember { mutableStateOf(false) }
    var zone by remember { mutableStateOf<String?>(null) }
    var page by remember { mutableStateOf<WebView?>(null) }

    var looking by remember { mutableStateOf(false) }
    val linker = rememberLauncherForActivityResult(ActivityResultContracts.StartIntentSenderForResult()) { result ->
        if (result.resultCode == Activity.RESULT_OK) ClockHub.address?.let { Pairing.watch(context, it) }
    }
    fun pick(device: BluetoothDevice) {
        looking = false
        ClockHub.devUrl = null
        ClockHub.address = device.address
        known = true
        ClockHub.restart()
        Pairing.associate(context, device.address) { linker.launch(IntentSenderRequest.Builder(it).build()) }
    }
    val bluetoothOn = rememberBluetoothOn()
    val off = !bluetoothOn && ClockHub.devUrl == null
    val enable = rememberLauncherForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
        if (result.resultCode == Activity.RESULT_OK && !known) looking = true
    }
    // with the permissions held: Bluetooth on first, then the search
    fun go() {
        if (!bluetoothIsOn(context)) enable.launch(Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE))
        else if (!known) looking = true
    }
    val permission = rememberLauncherForActivityResult(ActivityResultContracts.RequestMultiplePermissions()) { granted ->
        if (granted.values.all { it }) {
            problem = null
            go()
        } else {
            problem = ""
        }
    }
    fun search() {
        val missing = Pairing.permissions.filter { context.checkSelfPermission(it) != PackageManager.PERMISSION_GRANTED }
        if (missing.isEmpty()) go() else permission.launch(missing.toTypedArray())
    }
    fun forget() {
        scope.launch {
            val address = ClockHub.address
            ClockHub.forget()
            address?.let { Pairing.drop(context, it) }
            page?.destroy()
            page = null
            about = false
            refused = false
            known = false
        }
    }
    suspend fun ask() {
        if (asking) return
        asking = true
        justPaired = ClockHub.pair()
        refused = !justPaired
        asking = false
    }

    val updating = update
    val current = state
    LaunchedEffect(updating is ClockHub.Update.Running) { keepAwake(updating is ClockHub.Update.Running) }
    // the request goes out as soon as the clock says it does not know this phone
    LaunchedEffect(current is ClockHub.State.NeedsPairing, refused) {
        if (current is ClockHub.State.NeedsPairing && !asking && !refused) scope.launch { ask() }
    }
    LaunchedEffect(justPaired) {
        if (justPaired) zone = ClockHub.zoneToOffer()
    }
    // a lost or regained connection makes the page ask at once, so it says so too
    LaunchedEffect(current) {
        if (page == null && current is ClockHub.State.Ready && current.hello.proto == Proto.PROTO) {
            page = clockPage(context, scope) { ClockHub.startUpdate() }
        } else {
            page?.evaluateJavascript("window.onClockEvent&&onClockEvent('s')", null)
        }
    }
    LaunchedEffect(Unit) {
        ClockHub.events.collect { code -> page?.evaluateJavascript("window.onClockEvent&&onClockEvent('$code')", null) }
    }
    DisposableEffect(Unit) { onDispose { page?.destroy() } }

    // a paired clock and no Bluetooth: ask right away, and reconnect once it is on
    var wasOff by remember { mutableStateOf(false) }
    LaunchedEffect(off) {
        if (off) {
            wasOff = true
            val granted = Pairing.permissions.all { context.checkSelfPermission(it) == PackageManager.PERMISSION_GRANTED }
            if (known && granted) go()
        } else if (wasOff) {
            wasOff = false
            ClockHub.restart()
        }
    }

    val shown = page
    BackHandler(enabled = known && shown != null) { if (shown?.canGoBack() == true) shown.goBack() else finish() }

    when {
        !known && looking && !off -> Finder(::pick) { looking = false }
        !known -> Welcome(problem, off, ::search) { dev = true }
        updating != null -> Updating(updating, onClose = { ClockHub.update.value = null }, onAgain = { ClockHub.startUpdate() })
        off -> BluetoothOff(::search, ::forget)
        current is ClockHub.State.NeedsPairing || asking || refused ->
            Confirm(refused, asking, onAgain = { refused = false }, onForget = ::forget)
        current is ClockHub.State.Ready && current.hello.proto != Proto.PROTO ->
            Mismatch(current.hello.proto < Proto.PROTO, ClockHub.firmware() != null) { ClockHub.startUpdate() }
        shown == null -> Searching(::forget, current is ClockHub.State.OutOfReach)
        else -> Column(Modifier.fillMaxSize()) {
            StatusLine(current, syncedAt) { about = true }
            val version = (current as? ClockHub.State.Ready)?.hello?.version
            if (version != null) {
                val newer = compareVersions(BuildConfig.FIRMWARE_VERSION, version)
                val bundled = remember { ClockHub.firmware() != null }
                if (newer > 0 && bundled && ClockHub.devUrl == null) {
                    Banner(stringResource(R.string.update_available), stringResource(R.string.update)) { ClockHub.startUpdate() }
                } else if (newer < 0) {
                    Banner(stringResource(R.string.update_app_banner), null) {}
                }
            }
            // the same page comes back after another screen: take it out of the old holder
            AndroidView(factory = { shown.also { (it.parent as? ViewGroup)?.removeView(it) } }, Modifier.fillMaxSize())
        }
    }

    if (about) About(onClose = { about = false }, onForget = ::forget) { dev = true }
    if (dev) {
        DevAddress(ClockHub.devUrl ?: "http://10.0.2.2:8765", onClose = { dev = false }) { url ->
            ClockHub.devUrl = url
            dev = false
            about = false
            known = ClockHub.hasClock
            ClockHub.restart()
        }
    }
    zone?.let { rule ->
        ZoneOffer(rule, onNo = { zone = null }) {
            zone = null
            scope.launch { ClockHub.useZone(rule) }
        }
    }
}
