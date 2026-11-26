// BallClock: 128 table tennis balls on a WS2812B strip, Wemos D1 mini.
//
// - Wi-Fi setup: on first start (or after a long button press) the clock
//   opens the "BallClock-Setup" access point with a captive portal.
// - Time from NTP, time zone in settings (Moscow by default).
// - Settings page at http://ballclock.local/, firmware update at /update.
// - Button on D2: short press = next mode, hold 5 s = forget Wi-Fi.
// - Light sensor on A0 for auto brightness.
// - Strip data on GPIO3 (RX) through the ESP8266 DMA driver, so Wi-Fi
//   interrupts do not disturb the LED timing.
//
// Digit layout and font follow AlexGyver/BallClock (MIT).

#include <Arduino.h>
#include <ESP8266HTTPUpdateServer.h>
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <NeoPixelBus.h>
#include <WiFiManager.h>
#include <sys/time.h>
#include <time.h>

#include "font.h"
#include "layout.h"
#include "page.h"
#include "settings.h"

static constexpr uint8_t kButtonPin = D2;  // to GND, internal pull-up
static constexpr uint8_t kLightPin = A0;   // LDR to 3.3 V, 10k to GND
static constexpr char kHostname[] = "ballclock";
static constexpr char kApName[] = "BallClock-Setup";
static constexpr uint32_t kLongPressMs = 5000;
static constexpr uint16_t kMaPerChannel = 17;  // WS2812B at full, per colour
static constexpr uint16_t kMaIdle = 1;         // per LED, dark

NeoPixelBus<NeoGrbFeature, NeoEsp8266Dma800KbpsMethod> strip(LED_COUNT);
ESP8266WebServer server(80);
ESP8266HTTPUpdateServer updater;
WiFiManager wm;

Settings cfg;
RgbColor fb[LED_COUNT];
bool online = false;
uint32_t saveAt = 0;  // deferred flash write
float lightLevel = 512;
uint8_t flashButton = 0;  // frames of button feedback

// --- drawing ----------------------------------------------------------------

static void setDiag(int x, int y, const RgbColor& c) {
    if (x < 0 || y < 0 || x >= DIAG_W || y >= DIAG_H) return;
    uint8_t n = kDiag[y][x];
    if (n) fb[n - 1] = c;
}

// Calls fn(x, y) for every lit cell of the digit.
template <typename F>
static void forDigit(int x0, int y0, int d, F fn) {
    for (int c = 0; c < 3; c++)
        for (int r = 0; r < 5; r++)
            if (kFont3x5[d][c] >> r & 1) fn(x0 + c, y0 + r);
}

// Cells of HH:MM in the diagonal grid; hours < 10 have no leading digit.
template <typename F>
static void forTime(int h, int m, bool colon, F fn) {
    if (h >= 10) forDigit(1, 1, h / 10, fn);
    forDigit(5, 1, h % 10, fn);
    forDigit(11, 1, m / 10, fn);
    forDigit(15, 1, m % 10, fn);
    if (colon) {
        fn(9, 2);
        fn(9, 4);
    }
}

static RgbColor hsv(float h, float s, float v) {
    h -= floorf(h);
    return RgbColor(HsbColor(h, s, v));
}

static RgbColor scaled(const RgbColor& c, uint8_t k) {
    return RgbColor(c.R * k / 255, c.G * k / 255, c.B * k / 255);
}

static bool timeValid() { return time(nullptr) > 1700000000; }

static bool isNight(int hour) {
    if (!cfg.nightOn || cfg.nightFrom == cfg.nightTo) return false;
    if (cfg.nightFrom < cfg.nightTo) return hour >= cfg.nightFrom && hour < cfg.nightTo;
    return hour >= cfg.nightFrom || hour < cfg.nightTo;
}

static void render(uint8_t& outBright) {
    const float t = millis() / 1000.0f;
    for (auto& c : fb) c = RgbColor(0);

    // No Wi-Fi yet: pulsing blue dashes. Waiting for time: white dashes.
    if (!timeValid()) {
        const bool setup = wm.getConfigPortalActive();
        const float v = 0.35f + 0.25f * sinf(t * 3.0f);
        const RgbColor c = setup ? hsv(0.62f, 1.0f, v) : RgbColor(uint8_t(255 * v));
        for (int x : {1, 5, 11, 15})
            for (int k = 0; k < 3; k++) setDiag(x + k, 3, c);
        outBright = 120;
        return;
    }

    struct timeval tv;
    gettimeofday(&tv, nullptr);
    struct tm lt;
    localtime_r(&tv.tv_sec, &lt);
    const bool colon = tv.tv_usec < 500000;
    const int h = lt.tm_hour, m = lt.tm_min;
    const RgbColor ink(cfg.r, cfg.g, cfg.b);

    uint8_t mode = cfg.mode;
    if (isNight(h)) mode = kModeNight;

    switch (mode) {
        case kModeClock:
            forTime(h, m, colon, [&](int x, int y) { setDiag(x, y, ink); });
            break;
        case kModeGradient:
            for (int i = 0; i < LED_COUNT; i++)
                fb[i] = hsv(t / 120.0f + kLedX[i] / 600.0f + kLedY[i] / 1200.0f, 0.8f, 0.18f);
            forTime(h, m, colon, [&](int x, int y) { setDiag(x, y, RgbColor(255, 235, 210)); });
            break;
        case kModeRainbow:
            forTime(h, m, colon, [&](int x, int y) { setDiag(x, y, hsv(t / 30.0f + x / 24.0f, 1.0f, 1.0f)); });
            break;
        case kModeInverse:
            for (auto& c : fb) c = scaled(ink, 110);
            forTime(h, m, colon, [&](int x, int y) { setDiag(x, y, RgbColor(0)); });
            break;
        case kModeAurora:
            for (int i = 0; i < LED_COUNT; i++) {
                float wave = sinf(t * 0.6f + kLedX[i] / 40.0f) * 0.08f;
                fb[i] = hsv(t / 60.0f + kLedX[i] / 400.0f + wave, 0.9f, 0.45f);
            }
            forTime(h, m, colon, [&](int x, int y) { setDiag(x, y, RgbColor(0)); });
            break;
        default:  // night
            forTime(h, m, colon, [&](int x, int y) { setDiag(x, y, RgbColor(255, 20, 0)); });
            break;
    }

    if (mode == kModeNight) {
        outBright = cfg.nightBright;
    } else if (cfg.autoBright) {
        float k = constrain(lightLevel / 1023.0f, 0.0f, 1.0f);
        outBright = cfg.brightMin + (cfg.brightMax - cfg.brightMin) * k;
    } else {
        outBright = cfg.bright;
    }
}

// Scales the frame by brightness, then down to the current limit.
static void show(uint8_t bright) {
    if (flashButton) {
        for (auto& c : fb) c = RgbColor(40, 0, 0);
        flashButton--;
    }
    uint32_t sum = 0;
    for (int i = 0; i < LED_COUNT; i++) {
        fb[i] = scaled(fb[i], bright);
        sum += fb[i].R + fb[i].G + fb[i].B;
    }
    const uint32_t ma = sum * kMaPerChannel / 255 + LED_COUNT * kMaIdle;
    uint8_t k = 255;
    if (ma > cfg.maxMilliamps) k = 255UL * (cfg.maxMilliamps - LED_COUNT * kMaIdle) / (ma - LED_COUNT * kMaIdle);
    for (int i = 0; i < LED_COUNT; i++) strip.SetPixelColor(i, k == 255 ? fb[i] : scaled(fb[i], k));
    strip.Show();
}

// --- web ----------------------------------------------------------------------

static void sendState() {
    String j;
    j.reserve(512);
    j += F("{\"mode\":");
    j += cfg.mode;
    j += F(",\"modes\":[");
    for (int i = 0; i < kModeCount; i++) {
        if (i) j += ',';
        j += '"';
        j += kModeNames[i];
        j += '"';
    }
    j += F("],\"r\":");
    j += cfg.r;
    j += F(",\"g\":");
    j += cfg.g;
    j += F(",\"b\":");
    j += cfg.b;
    j += F(",\"bright\":");
    j += cfg.bright;
    j += F(",\"autoBright\":");
    j += cfg.autoBright;
    j += F(",\"brightMin\":");
    j += cfg.brightMin;
    j += F(",\"brightMax\":");
    j += cfg.brightMax;
    j += F(",\"nightOn\":");
    j += cfg.nightOn;
    j += F(",\"nightFrom\":");
    j += cfg.nightFrom;
    j += F(",\"nightTo\":");
    j += cfg.nightTo;
    j += F(",\"nightBright\":");
    j += cfg.nightBright;
    j += F(",\"light\":");
    j += int(lightLevel);
    j += F(",\"tz\":\"");
    j += cfg.tz;
    j += F("\",\"time\":\"");
    if (timeValid()) {
        time_t now = time(nullptr);
        char buf[8];
        strftime(buf, sizeof(buf), "%H:%M", localtime(&now));
        j += buf;
    }
    j += F("\"}");
    server.send(200, F("application/json"), j);
}

static uint8_t argByte(const char* name, uint8_t lo, uint8_t hi, uint8_t cur) {
    if (!server.hasArg(name)) return cur;
    return constrain(server.arg(name).toInt(), lo, hi);
}

static void handleSet() {
    cfg.mode = argByte("mode", 0, kModeCount - 1, cfg.mode);
    cfg.r = argByte("r", 0, 255, cfg.r);
    cfg.g = argByte("g", 0, 255, cfg.g);
    cfg.b = argByte("b", 0, 255, cfg.b);
    cfg.bright = argByte("bright", 1, 255, cfg.bright);
    cfg.autoBright = argByte("autoBright", 0, 1, cfg.autoBright);
    cfg.brightMin = argByte("brightMin", 1, 255, cfg.brightMin);
    cfg.brightMax = argByte("brightMax", 1, 255, cfg.brightMax);
    cfg.nightOn = argByte("nightOn", 0, 1, cfg.nightOn);
    cfg.nightFrom = argByte("nightFrom", 0, 23, cfg.nightFrom);
    cfg.nightTo = argByte("nightTo", 0, 23, cfg.nightTo);
    cfg.nightBright = argByte("nightBright", 1, 255, cfg.nightBright);
    if (cfg.brightMin > cfg.brightMax) std::swap(cfg.brightMin, cfg.brightMax);
    if (server.hasArg("tz")) {
        String tz = server.arg("tz");
        tz.trim();
        if (tz.length() && tz.length() < sizeof(cfg.tz)) {
            strlcpy(cfg.tz, tz.c_str(), sizeof(cfg.tz));
            setenv("TZ", cfg.tz, 1);
            tzset();
        }
    }
    saveAt = millis() + 3000;
    sendState();
}

static void startOnline() {
    online = true;
    configTime(cfg.tz, "pool.ntp.org", "time.google.com");
    MDNS.begin(kHostname);
    MDNS.addService("http", "tcp", 80);
    server.on("/", [] { server.send_P(200, "text/html", kPage); });
    server.on("/api/state", sendState);
    server.on("/api/set", HTTP_POST, handleSet);
    updater.setup(&server, "/update");
    server.begin();
    Serial.printf("online: http://%s.local/ (%s)\n", kHostname, WiFi.localIP().toString().c_str());
}

// --- button -------------------------------------------------------------------

static void pollButton() {
    static bool down = false;
    static uint32_t since = 0;
    static bool longDone = false;
    const bool pressed = digitalRead(kButtonPin) == LOW;
    const uint32_t now = millis();
    if (pressed && !down) {
        down = true;
        since = now;
        longDone = false;
    } else if (pressed && down && !longDone && now - since > kLongPressMs) {
        longDone = true;
        flashButton = 40;
        for (int i = 0; i < 40; i++) show(255), delay(20);
        wm.resetSettings();
        ESP.restart();
    } else if (!pressed && down) {
        down = false;
        if (!longDone && now - since > 40) {
            cfg.mode = (cfg.mode + 1) % kModeCount;
            saveAt = now + 3000;
        }
    }
}

// --- main -----------------------------------------------------------------------

void setup() {
    Serial.begin(115200, SERIAL_8N1, SERIAL_TX_ONLY);  // RX is the LED pin
    pinMode(kButtonPin, INPUT_PULLUP);
    loadSettings(cfg);
    setenv("TZ", cfg.tz, 1);
    tzset();

    strip.Begin();
    strip.Show();

    WiFi.mode(WIFI_STA);
    WiFi.hostname(kHostname);
    wm.setConfigPortalBlocking(false);
    wm.setConfigPortalTimeout(0);
    wm.setTitle("BallClock");
    if (wm.autoConnect(kApName)) startOnline();
}

void loop() {
    static uint32_t frameAt = 0, lightAt = 0;
    const uint32_t now = millis();

    wm.process();
    if (!online && WiFi.status() == WL_CONNECTED && !wm.getConfigPortalActive()) startOnline();
    if (online) {
        server.handleClient();
        MDNS.update();
    }
    pollButton();

    if (now - lightAt >= 100) {
        lightAt = now;
        lightLevel += (analogRead(kLightPin) - lightLevel) * 0.05f;
    }
    if (saveAt && int32_t(now - saveAt) >= 0) {
        saveAt = 0;
        saveSettings(cfg);
    }
    if (now - frameAt >= 20) {  // 50 fps
        frameAt = now;
        uint8_t bright;
        render(bright);
        show(bright);
    }
}
