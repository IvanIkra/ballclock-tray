package app.ballclock.ble

import java.util.UUID

/**
 * The Bluetooth LE contract with the clock. The same values are in
 * firmware/clock/src/ble_proto.h; tests/test_ble_proto.py keeps the two in step.
 */
object Proto {
    val SERVICE: UUID = UUID.fromString("2d8613eb-ef73-4146-ab49-375f5e7800dc")
    val RPC_REQ: UUID = UUID.fromString("09e44771-1314-4d8a-a5e8-6e753a4938db")
    val RPC_RSP: UUID = UUID.fromString("b99fc141-f061-4c21-97d6-1fb77ce50b3a")
    val EVENT: UUID = UUID.fromString("181e68de-0013-49f2-a102-75c87c8da485")
    val OTA_DATA: UUID = UUID.fromString("5e0b9329-1754-47b1-a689-2319347cb0e3")
    const val NAME = "BallClock"

    /** Grows with a change an older side cannot follow; /api/hello and /api/ota never change. */
    const val PROTO = 1

    /** A characteristic value is at most this long, whatever the MTU. */
    const val MAX_VALUE = 512
    const val FRAME_FIRST = 0x01
    const val FRAME_LAST = 0x02
    const val MAX_REQUEST = 16384
    const val REQUEST_TIMEOUT_MS = 5000L

    const val EVENT_STATE = 's'
    const val EVENT_UPDATE = 'u'
    const val EVENT_OTA = 'o'

    const val COMPANY_ID = 0xFFFF
    const val ADV_TIME_VALID = 0x01
    const val ADV_PAIRED = 0x02
    const val ADV_WIFI_ONLINE = 0x04

    const val OTA_CHUNK = 4096
    const val OTA_WINDOW = 8

    const val MTU = 517
}
