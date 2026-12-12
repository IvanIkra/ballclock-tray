#include "ota.h"

#include <Arduino.h>
#include <Update.h>
#include <freertos/stream_buffer.h>
#include <mbedtls/sha256.h>

#include "ble.h"
#include "ble_proto.h"

static constexpr uint32_t kStallMs = 20000;

static volatile bool active = false, resend = false;
static bool unsent = false, unsentAgain = false;  // an event the radio had no room for
static size_t unsentOffset = 0;
static uint16_t owner = 0;
static size_t total = 0, written = 0, nextAck = 0;
static volatile size_t received = 0;  // taken into the buffer, by the NimBLE task
static volatile uint32_t dataAt = 0;
static StreamBufferHandle_t buffer = nullptr;  // made once and kept: the NimBLE task uses it
static mbedtls_sha256_context sha;
static uint8_t expect[32];

bool otaActive() { return active; }
uint16_t otaConn() { return owner; }
uint16_t otaProgress() { return total ? uint16_t(uint64_t(written) * 65535 / total) : 0; }

static void sendUnsent() {
    const uint32_t v = unsentOffset;
    const uint8_t e[6] = {uint8_t(kEventOta), uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24),
                          uint8_t(unsentAgain)};
    unsent = !bleEvent(owner, e, sizeof(e));
}

// Kept until it has gone out: without it the phone waits for ever. A "send
// again" still waiting is not replaced by an acknowledgement.
static void acknowledge(size_t offset, bool again) {
    if (unsent && unsentAgain && !again) return;
    unsentOffset = offset;
    unsentAgain = again;
    sendUnsent();
}

static bool fromHex(const std::string& s, uint8_t* out, size_t n) {
    if (s.size() != 2 * n) return false;
    for (size_t i = 0; i < 2 * n; i++) {
        const char c = s[i];
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return false;
        out[i / 2] = i % 2 ? out[i / 2] << 4 | d : d;
    }
    return true;
}

const char* otaBegin(uint16_t conn, size_t size, const std::string& sha256) {
    if (active || Update.isRunning()) return "an update is already running";
    if (!size || !fromHex(sha256, expect, sizeof(expect))) return "bad size or checksum";
    if (!buffer) buffer = xStreamBufferCreate(kOtaChunk * kOtaWindow + 1024, 1);
    if (!buffer) return "not enough memory";
    xStreamBufferReset(buffer);
    if (!Update.begin(size)) return Update.errorString();
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts_ret(&sha, 0);
    owner = conn;
    total = size;
    written = received = 0;
    nextAck = kOtaChunk;
    resend = unsent = false;
    dataAt = millis();
    active = true;
    Serial.printf("update: %u bytes over Bluetooth\n", unsigned(size));
    return nullptr;
}

void otaData(uint16_t conn, const uint8_t* data, size_t n) {
    static size_t askedFor = SIZE_MAX;  // one "send again" for each gap
    if (!active || conn != owner || n <= 4) return;
    const uint32_t offset = data[0] | data[1] << 8 | data[2] << 16 | uint32_t(data[3]) << 24;
    const size_t len = n - 4;
    if (offset == received && received + len <= total && xStreamBufferSpacesAvailable(buffer) >= len) {
        xStreamBufferSend(buffer, data + 4, len, 0);
        received = received + len;
        dataAt = millis();
        askedFor = SIZE_MAX;
    } else if (askedFor != received) {
        askedFor = received;
        resend = true;
    }
}

void otaAbort() {
    if (!active) return;
    active = false;
    Update.abort();
    mbedtls_sha256_free(&sha);
    Serial.println("update: aborted");
}

static void writeSome() {
    static uint8_t block[kOtaChunk];
    const size_t n = xStreamBufferReceive(buffer, block, sizeof(block), 0);
    if (!n) return;
    if (Update.write(block, n) != n) {
        Serial.printf("update: %s\n", Update.errorString());
        otaAbort();
        return;
    }
    mbedtls_sha256_update_ret(&sha, block, n);
    written += n;
    if (written >= nextAck || written == total) {
        acknowledge(written, false);
        nextAck = (written / kOtaChunk + 1) * kOtaChunk;
    }
}

void otaLoop() {
    if (!active) return;
    if (unsent) sendUnsent();
    if (resend) {
        resend = false;
        acknowledge(received, true);
    }
    writeSome();
    if (active && written < total && millis() - dataAt > kStallMs) otaAbort();
}

const char* otaEnd() {
    if (!active) return "no update is running";
    while (active && !xStreamBufferIsEmpty(buffer)) writeSome();
    if (!active) return "writing to flash failed";
    if (written != total) {
        otaAbort();
        return "the file did not arrive whole";
    }
    uint8_t got[32];
    mbedtls_sha256_finish_ret(&sha, got);
    if (memcmp(got, expect, sizeof(got))) {
        otaAbort();
        return "the checksum does not match";
    }
    active = false;
    mbedtls_sha256_free(&sha);
    return Update.end() ? nullptr : Update.errorString();
}
