package app.ballclock.companion

import android.companion.CompanionDeviceService
import android.os.Build
import androidx.annotation.RequiresApi
import app.ballclock.ClockHub
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.launch

/**
 * The system binds this when the paired clock comes into range: after a power
 * cut it gets the time back without anybody opening the app.
 */
@RequiresApi(Build.VERSION_CODES.S)
class PresenceService : CompanionDeviceService() {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)

    @Deprecated("Newer versions still call it")
    override fun onDeviceAppeared(address: String) {
        ClockHub.init(this)
        scope.launch { ClockHub.visit() }
    }

    @Deprecated("Newer versions still call it")
    override fun onDeviceDisappeared(address: String) {
    }

    override fun onDestroy() {
        scope.cancel()
        super.onDestroy()
    }
}
