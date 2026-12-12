// The Bluetooth LE contract between the clock and the Android app. The same
// values are in android/app/src/main/java/app/ballclock/ble/Proto.kt; a test
// (tests/test_ble_proto.py) keeps the two in step.
#pragma once
#include <stddef.h>
#include <stdint.h>

// One service; the advertisement carries its UUID.
static constexpr char kBleService[] = "2d8613eb-ef73-4146-ab49-375f5e7800dc";
static constexpr char kBleRpcReq[] = "09e44771-1314-4d8a-a5e8-6e753a4938db";   // phone -> clock: requests
static constexpr char kBleRpcRsp[] = "b99fc141-f061-4c21-97d6-1fb77ce50b3a";   // clock -> phone: replies
static constexpr char kBleEvent[] = "181e68de-0013-49f2-a102-75c87c8da485";    // clock -> phone: events
static constexpr char kBleOtaData[] = "5e0b9329-1754-47b1-a689-2319347cb0e3";  // phone -> clock: firmware
static constexpr char kBleName[] = "BallClock";

// Grows with a change that an older app or clock cannot follow. /api/hello and
// /api/ota/* stay the same across all versions, so any app can always update
// any clock.
static constexpr int kProto = 1;

// A frame is [request id][flags][part of the payload]. A characteristic value
// is at most kMaxValue bytes (Android cuts longer ones), whatever the MTU.
static constexpr size_t kMaxValue = 512;
static constexpr uint8_t kFrameFirst = 0x01;
static constexpr uint8_t kFrameLast = 0x02;
static constexpr size_t kMaxRequest = 16384;
static constexpr uint32_t kRequestTimeoutMs = 5000;

// First byte of an event notification.
static constexpr char kEventState = 's';   // the clock changed by itself
static constexpr char kEventUpdate = 'u';  // firmware is coming in from elsewhere
// + u32 LE offset of firmware data received + u8: 0 an acknowledgement, 1 send
// again from there
static constexpr char kEventOta = 'o';

// Manufacturer data in the scan response: [company id][proto][flags].
static constexpr uint16_t kCompanyId = 0xFFFF;
static constexpr uint8_t kAdvTimeValid = 0x01;
static constexpr uint8_t kAdvPaired = 0x02;
static constexpr uint8_t kAdvWifiOnline = 0x04;

// Firmware over BLE: an acknowledgement every kOtaChunk bytes, at most
// kOtaWindow chunks unacknowledged.
static constexpr size_t kOtaChunk = 4096;
static constexpr int kOtaWindow = 8;
