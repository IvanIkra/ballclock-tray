// Firmware over BLE: /api/ota/begin, data written to the ota_data
// characteristic as [u32 LE offset][bytes], acknowledged by events, then
// /api/ota/end checks the SHA-256 and switches to the new firmware.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include <string>

bool otaActive();
uint16_t otaConn();
// nullptr when it can begin, else why not.
const char* otaBegin(uint16_t conn, size_t size, const std::string& sha256);
void otaData(uint16_t conn, const uint8_t* data, size_t n);  // in the NimBLE task
void otaLoop();  // writes what has come in to flash
const char* otaEnd();  // nullptr when the new firmware is ready to boot
void otaAbort();
uint16_t otaProgress();  // 0..65535
