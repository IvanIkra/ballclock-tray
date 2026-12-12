#include "net.h"

#include <Preferences.h>
#include <WiFi.h>
#include <esp_mac.h>
#include <esp_random.h>
#include <esp_wifi.h>

#include "json.h"

static constexpr uint32_t kRetryMs = 15000;
static constexpr uint32_t kConnectMs = 20000;           // then "failed", while the retries go on
static constexpr uint32_t kBootWaitMs = 30000;          // for the home network before the access point
static constexpr uint32_t kBootWaitNoneMs = 3000;       // when none is stored
static constexpr uint32_t kApMs = 15UL * 60 * 1000;     // an access point opened by request
static constexpr uint32_t kApLingerMs = 20000;          // an automatic one, after it is no longer needed
static constexpr uint32_t kIdleStaMs = 60000;           // the radio off again after a scan
static constexpr uint32_t kScanKeepMs = 10000;
// Full power (20 dBm) is not needed indoors and heats the small board in its
// closed box; 15 dBm still covers a flat.
static constexpr wifi_power_t kTxPower = WIFI_POWER_15dBm;

static char ssid[33], apName[16], apPass[9];
static bool online = false, saved = false, failed = false, scanning = false, paused = false;
static bool apUp = false, apAuto = false, bootDecided = false;
static const char* reason = "";
static uint32_t rev = 1, retries = 0;
static uint32_t connectAt = 0, lostAt = 0, retryAt = 0, apTouchAt = 0, closeAt = 0, userAt = 0, staUsedAt = 0;
static uint32_t scanAt = 0;
static String scanList;
static volatile uint8_t lastDisconnect = 0;  // from the Wi-Fi task

static void onEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
    if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
        const uint8_t r = info.wifi_sta_disconnected.reason;
        Serial.printf("wifi: disconnected, reason %d\n", r);
        if (r != WIFI_REASON_ASSOC_LEAVE) lastDisconnect = r;  // our own disconnect() says nothing
    } else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
        Serial.printf("wifi: got %s, rssi %d\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
    }
}

static const char* reasonName(uint8_t r) {
    switch (r) {
        case 0: return "noanswer";
        case WIFI_REASON_NO_AP_FOUND: return "notfound";
        case WIFI_REASON_AUTH_EXPIRE:
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_HANDSHAKE_TIMEOUT: return "password";
        default: return "noanswer";
    }
}

static void staOn() {
    if (!(WiFi.getMode() & WIFI_MODE_STA)) {
        WiFi.enableSTA(true);
        WiFi.setTxPower(kTxPower);
    }
    staUsedAt = millis();
}

static void join() {
    staOn();
    WiFi.setAutoReconnect(true);
    WiFi.begin();  // the stored network
}

static bool webHome = false;

bool netWebHome() { return webHome; }

void netSetWebHome(bool on) {
    if (on == webHome) return;
    webHome = on;
    rev++;
    Preferences p;
    if (!p.begin("ballclock", false)) return;
    p.putBool("webhome", on);
    p.end();
}

static void loadStored() {
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(apName, sizeof(apName), "BallClock-%02X%02X", mac[4], mac[5]);
    Preferences p;
    if (!p.begin("ballclock", false)) return;
    webHome = p.getBool("webhome", false);
    // random, made once and kept: the MAC is heard on the air, so nothing can
    // be derived from it; a full reset leaves it, for the sticker in the lid
    if (p.getString("appass", apPass, sizeof(apPass)) != sizeof(apPass)) {
        snprintf(apPass, sizeof(apPass), "%08u", unsigned(esp_random() % 100000000u));
        p.putString("appass", apPass);
    }
    p.end();
}

void netBegin() {
    WiFi.onEvent(onEvent);
    WiFi.setHostname("ballclock");  // before the mode, or the ESP32 ignores it
    WiFi.mode(WIFI_STA);
    WiFi.setTxPower(kTxPower);
    wifi_config_t conf;
    if (esp_wifi_get_config(WIFI_IF_STA, &conf) == ESP_OK) {
        memcpy(ssid, conf.sta.ssid, sizeof(conf.sta.ssid));
        ssid[sizeof(ssid) - 1] = 0;
    }
    saved = ssid[0] != 0;
    loadStored();  // after the radio is on: esp_random() is then truly random
    connectAt = millis();
    // Never wait for the router here: after a power cut the clock may boot
    // before it, and netLoop() keeps retrying.
    if (saved) join();
    else WiFi.mode(WIFI_OFF);
}

bool netOnline() { return online; }
bool netSaved() { return saved; }
const char* netSsid() { return ssid; }
const char* netStatus() { return online ? "online" : !saved ? "off" : failed ? "failed" : "connecting"; }
const char* netReason() { return failed ? reason : ""; }
uint32_t netRetries() { return retries; }
uint32_t netRevision() { return rev; }

bool apOn() { return apUp; }
bool apAutomatic() { return apUp && apAuto; }
const char* apSsid() { return apName; }
const char* apPassword() { return apPass; }
int apClients() { return apUp ? WiFi.softAPgetStationNum() : 0; }
void apTouch() { apTouchAt = millis(); }

static void startAp(bool automatic) {
    apTouch();
    if (apUp) return;
    if (!WiFi.softAP(apName, apPass)) return;
    WiFi.setTxPower(kTxPower);
    apUp = true;
    apAuto = automatic;
    closeAt = 0;
    rev++;
    Serial.printf("ap: %s, http://%s/\n", apName, WiFi.softAPIP().toString().c_str());
}

void apOpen() {
    bootDecided = true;
    startAp(false);
}

void apClose() {
    bootDecided = true;
    if (!apUp) return;
    WiFi.softAPdisconnect(true);
    apUp = false;
    rev++;
    Serial.println("ap: closed");
}

// --- scanning --------------------------------------------------------------------------

static void collectScan() {
    if (!scanning) return;
    const int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) return;
    scanning = false;
    staUsedAt = scanAt = millis();
    scanList = "[";
    int listed = 0;
    for (int i = 0; i < n && listed < 24; i++) {  // strongest first
        const String name = WiFi.SSID(i);
        if (!name.length()) continue;
        bool seen = false;
        for (int k = 0; k < i && !seen; k++) seen = WiFi.SSID(k) == name;
        if (seen) continue;
        if (listed++) scanList += ',';
        scanList += F("{\"ssid\":");
        jsonString(scanList, name.c_str());
        scanList += F(",\"rssi\":");
        scanList += WiFi.RSSI(i);
        scanList += F(",\"secure\":");
        scanList += WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? F("false}") : F("true}");
    }
    scanList += ']';
    WiFi.scanDelete();
    if (saved && !online && !paused) join();
}

String netScan() {
    collectScan();
    if (!scanning && scanList.length() && millis() - scanAt < kScanKeepMs) return scanList;
    if (!scanning) {
        staOn();
        if (!online) {  // a scan fails while the station is connecting
            WiFi.setAutoReconnect(false);
            WiFi.disconnect();
        }
        scanList = "";
        scanning = WiFi.scanNetworks(true) != WIFI_SCAN_FAILED;
        if (!scanning) return "[]";
    }
    return F("{\"scanning\":true}");
}

// --- the home network ---------------------------------------------------------------------

void netConnect(const String& name, const String& pass) {
    staOn();
    strlcpy(ssid, name.c_str(), sizeof(ssid));
    saved = true;
    failed = false;
    online = false;
    paused = false;
    lastDisconnect = 0;
    userAt = connectAt = lostAt = retryAt = millis();
    WiFi.setAutoReconnect(true);
    WiFi.disconnect();
    WiFi.begin(name.c_str(), pass.length() ? pass.c_str() : nullptr);  // stored by the core
    rev++;
}

void netForget() {
    staOn();  // the core erases the stored network only with the station on
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false, true);
    ssid[0] = 0;
    saved = online = failed = paused = false;
    rev++;
}

void netLoop(bool hasPhones) {
    const uint32_t now = millis();
    collectScan();
    // status() may still say connected just after a new network was asked for
    const bool up = WiFi.status() == WL_CONNECTED && (!userAt || now - userAt > 1500);
    if (up != online) {
        online = up;
        rev++;
        if (up) {
            failed = false;
            lastDisconnect = 0;
        } else {
            connectAt = now;
        }
    }
    if (saved && !online && !failed && now - connectAt >= kConnectMs) {
        failed = true;
        reason = reasonName(lastDisconnect);
        rev++;
    }
    // While someone is on the access point the station stops looking for its
    // network: each scan takes the radio to other channels and drops them.
    const bool joining = userAt && now - userAt < kConnectMs;
    const bool pause = saved && !online && !joining && apClients() > 0;
    if (pause != paused) {
        paused = pause;
        if (pause) {
            WiFi.setAutoReconnect(false);
            WiFi.disconnect();
        } else if (saved) {
            join();
        }
    }
    // Reconnects on its own after any drop: in tests the core did not recover
    // from every disconnect.
    if (!saved || online || paused || scanning) {
        lostAt = 0;
    } else {
        if (!lostAt) lostAt = retryAt = now;
        if (now - lostAt >= kRetryMs && now - retryAt >= kRetryMs) {
            retryAt = now;
            retries++;
            Serial.printf("wifi: retry %u\n", unsigned(retries));
            WiFi.disconnect();
            join();
        }
    }
    if (!bootDecided) {
        if (hasPhones || online) {
            bootDecided = true;
        } else if (now >= (saved ? kBootWaitMs : kBootWaitNoneMs)) {
            bootDecided = true;
            startAp(true);
        }
    }
    if (apUp && apAuto) {
        // not at once: the page on it has to see that the clock joined
        if (!hasPhones && !online) closeAt = 0;
        else if (!closeAt) closeAt = now + kApLingerMs;
        else if (int32_t(now - closeAt) >= 0) apClose();
    } else if (apUp && now - apTouchAt >= kApMs) {
        apClose();
    }
    if (!saved && !scanning && (WiFi.getMode() & WIFI_MODE_STA) && now - staUsedAt >= kIdleStaMs) WiFi.enableSTA(false);
}
