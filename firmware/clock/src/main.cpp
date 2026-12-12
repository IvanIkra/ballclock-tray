// BallClock: 128 table tennis balls on a WS2812B strip, ESP32-S3 SuperMini.
//
// - Control from the Android app over Bluetooth LE (ble.h): the app shows the
//   same settings page and sends the same requests. A phone is admitted with a
//   touch of the button while the clock blinks "BT".
// - Wi-Fi is optional (net.h). Time comes from NTP when there is Wi-Fi, else
//   from the phone; time zone in settings (Moscow by default).
// - Settings page also at http://192.168.4.1/ on the backup access point, and,
//   when switched on, at http://ballclock.local/ on the home network (off by
//   default: the page has no password). The access point opens by itself when
//   there is no phone and no network. Firmware updates come from the app or
//   from that page (POST /update); the clock shows them as a green ring.
// - Button on GPIO8: short press = next scene (or next background when no
//   scene is saved), double press = next background; dots on the bottom row
//   say which one it is. A hold of 2 s darkens
//   the clock and fills a ring round the edge: letting go while it says "IP"
//   (blue, up to 3.5 s) scrolls the clock's IP address; with the page not on
//   the home network (or no Wi-Fi) it says "AP" instead and opens the backup
//   access point. Then it says "RST"
//   in red. Once the ring closes (4.5 s) "RST" blinks for 5 s: a second hold
//   started in that time fills the clock red over 3 s and forgets Wi-Fi and
//   the phones.
//   Letting go early, a tap or no second hold cancels. The TTP223 lets go
//   by itself after some seconds of touch, so no hold is longer than that.
// - Light sensor on GPIO9 (ADC1) for auto brightness and the night mode.
// - Optional weather from open-meteo.com (no key) for the Weather background
//   and the temperature display.
// - Strip data on GPIO4 through the LCD peripheral with DMA: the whole frame
//   is encoded in RAM first and goes out without the CPU. The RMT output
//   used before is fed 48 bits at a time by an interrupt; when that was late
//   (flash writes, Wi-Fi) the rest of the strip got stray bits for a frame,
//   seen as random green balls after some point.
//
// Rendering lives in engine.h and builds on a desktop too (see sim/).
// Digit layout, fonts, palettes, the gradient and noise backgrounds follow
// AlexGyver/BallClock (MIT).

#include <Arduino.h>
#include <EEPROM.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <NeoPixelBus.h>
#include <Update.h>
#include <esp_sntp.h>
#include <esp_system.h>
#include <sys/time.h>
#include <time.h>

#include "ble.h"
#include "engine.h"
#include "font.h"
#include "json.h"
#include "net.h"
#include "ota.h"
#include "page_gz.h"
#include "palettes.h"
#include "phones.h"
#include "rpc.h"
#include "settings.h"

static constexpr uint8_t kStripPin = 4;   // to the 74AHCT125, then DIN
static constexpr uint8_t kButtonPin = 8;  // TTP223 OUT, either polarity
static constexpr uint8_t kLightPin = 9;   // ADC1: LDR to 3.3 V, 10k to GND
static constexpr char kHostname[] = "ballclock";
static constexpr char kVersion[] = "2.1";  // shown on the settings page, compared by the app
static constexpr uint32_t kHoldMs = 2000;     // a hold, not a press: the ring starts
static constexpr uint32_t kRingMs = 4500;     // the ring closes: ask for the tap
static constexpr uint32_t kConfirmMs = 5000;  // time to start the confirming hold
static constexpr uint32_t kFillMs = 3000;     // the confirming hold
static constexpr uint32_t kDoublePressMs = 350;
static constexpr uint16_t kMaPerChannel = 17;  // WS2812B at full, per colour
static constexpr uint16_t kMaIdle = 1;         // per LED, dark
static constexpr uint32_t kWeatherEveryMs = 15UL * 60 * 1000;
static constexpr uint32_t kWeatherRetryMs = 60UL * 1000;
static constexpr uint32_t kPairMs = 30000;                  // to touch the button for a new phone
static constexpr uint32_t kNtpTrustMs = 6UL * 60 * 60 * 1000;  // a phone does not overrule a fresh sync
static constexpr uint32_t kWeatherStaleMs = 3UL * 60 * 60 * 1000;

// One lane of the 8-lane LCD output; NeoEsp32Rmt0Ws2812xMethod is the old RMT way.
NeoPixelBus<NeoGrbFeature, NeoEsp32LcdX8Ws2812xMethod> strip(LED_COUNT, kStripPin);
WebServer server(80);

Settings cfg;
Rgb fb[LED_COUNT];
uint32_t saveAt = 0;  // deferred flash write
float lightLevel = 512;
uint8_t flashButton = 0;  // frames of button feedback
uint16_t holdRing = 0;    // ring progress while the button is held, 0..65535
uint32_t confirmUntil = 0;  // waiting for the confirming hold until then, 0 = not
uint16_t fillRed = 0;       // confirming hold progress, 0..65535
Weather weather{false, 0, 0};       // written by the weather task, under weatherMux
volatile uint32_t weatherAt = 0;    // last successful fetch
uint32_t weatherTryAt = 0;
volatile bool weatherDue = true;
uint8_t playlistScene = 0;
uint32_t playlistAt = 0;

static Weather currentWeather(uint32_t& at);

// --- settings -------------------------------------------------------------------

static void loadSettings() {
    EEPROM.begin(sizeof(Settings));
    EEPROM.get(0, cfg);
    if (cfg.magic != kSettingsMagic) defaultSettings(cfg);
    if (cfg.timeExt != kTimeExt) defaultTimeExt(cfg);  // saved by an older firmware
    sanitizeLook(cfg.look);
    for (auto& s : cfg.scenes) sanitizeLook(s);
    for (int i = 0; i < kFieldCount; i++) {
        fieldSet(cfg, kFields[i], fieldGet(cfg, kFields[i]));
    }
    if (!(cfg.lat >= -90 && cfg.lat <= 90) || !(cfg.lon >= -180 && cfg.lon <= 180)) cfg.lat = cfg.lon = 0;
    cfg.tz[sizeof(cfg.tz) - 1] = 0;
    cfg.place[sizeof(cfg.place) - 1] = 0;
}

static void saveLater() { saveAt = millis() + 3000; }

// --- the owner's own animations ------------------------------------------------------
// One small file each on the spare flash partition (LittleFS), apart from the
// settings, whose layout stays as it was: /mix0../mix3 hold a Mix as is,
// /paint0../paint3 a Paint.

static Mix mixes[kMixSlots];
static Paint paints[kPaintSlots];
static UserPal userPals[kUserPals];
static bool mixUsed[kMixSlots], paintUsed[kPaintSlots], palUsed[kUserPals];
static uint8_t mixDirty = 0, paintDirty = 0, palDirty = 0;  // bit k: the file to be written with the next save
static bool filesOk = false;
static uint32_t animRev = 1;  // changes with every edit, so other open pages fetch them again

// The scenes' names, UTF-8, empty when the owner gave none; in /names, apart
// from the settings too.
static constexpr int kNameBytes = 24;
static char sceneNames[kSceneCount][kNameBytes];
static bool namesDirty = false;

static String mixPath(int k) { return String("/mix") + k; }
static String paintPath(int k) { return String("/paint") + k; }
static String palPath(int k) { return String("/pal") + k; }

static bool readFile(const String& path, void* data, size_t n) {
    if (!filesOk) return false;
    File f = LittleFS.open(path, "r");
    const bool ok = f && f.read(static_cast<uint8_t*>(data), n) == n;
    if (f) f.close();
    return ok;
}

static void writeFile(const String& path, bool used, const void* data, size_t n) {
    if (!filesOk) return;
    if (!used) {
        LittleFS.remove(path);
        return;
    }
    File f = LittleFS.open(path, "w");
    if (!f) return;
    f.write(static_cast<const uint8_t*>(data), n);
    f.close();
}

static void loadAnims() {
    filesOk = LittleFS.begin(true);  // formats the partition on the first start
    if (!filesOk) Serial.println("files: LittleFS did not mount, own animations are not kept");
    if (!readFile("/names", sceneNames, sizeof(sceneNames))) memset(sceneNames, 0, sizeof(sceneNames));
    for (auto& n : sceneNames) n[kNameBytes - 1] = 0;
    for (int k = 0; k < kMixSlots; k++) {
        mixUsed[k] = readFile(mixPath(k), &mixes[k], sizeof(Mix));
        if (mixUsed[k]) sanitizeMix(mixes[k]);
        engineSetMix(k, mixUsed[k] ? &mixes[k] : nullptr);
    }
    for (int k = 0; k < kUserPals; k++) {
        palUsed[k] = readFile(palPath(k), &userPals[k], sizeof(UserPal));
        if (palUsed[k]) sanitizeUserPal(userPals[k]);
        engineSetPalette(k, palUsed[k] ? userPals[k].colours : nullptr);
    }
    for (int k = 0; k < kPaintSlots; k++) {
        paintUsed[k] = readFile(paintPath(k), &paints[k], sizeof(Paint));
        if (paintUsed[k]) sanitizePaint(paints[k]);
        engineSetPaint(k, paintUsed[k] ? &paints[k] : nullptr);
    }
}

static void saveAnims() {
    for (int k = 0; k < kMixSlots; k++)
        if (mixDirty >> k & 1) writeFile(mixPath(k), mixUsed[k], &mixes[k], sizeof(Mix));
    for (int k = 0; k < kPaintSlots; k++)
        if (paintDirty >> k & 1) writeFile(paintPath(k), paintUsed[k], &paints[k], sizeof(Paint));
    if (namesDirty) writeFile("/names", true, sceneNames, sizeof(sceneNames));
    for (int k = 0; k < kUserPals; k++)
        if (palDirty >> k & 1) writeFile(palPath(k), palUsed[k], &userPals[k], sizeof(UserPal));
    mixDirty = paintDirty = palDirty = 0;
    namesDirty = false;
}

// A name as the page sends it: no quotes, backslashes or control characters,
// so it goes into the JSON as it is, cut at a whole character.
static void setSceneName(int slot, const String& name) {
    char* out = sceneNames[slot];
    size_t n = 0;
    for (size_t i = 0; i < name.length() && n < kNameBytes - 1; i++) {
        const uint8_t c = name[i];
        if (c < 32 || c == '"' || c == '\\') continue;
        out[n++] = c;
    }
    // a multi-byte character cut at the end goes
    size_t lead = n;
    while (lead && (uint8_t(out[lead - 1]) & 0xC0) == 0x80) lead--;
    if (lead && uint8_t(out[lead - 1]) >= 0xC0) {
        const uint8_t c = out[lead - 1];
        const size_t need = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
        if (n - (lead - 1) < need) n = lead - 1;
    }
    out[n] = 0;
    namesDirty = true;
}

static void saveSettings() {
    EEPROM.put(0, cfg);
    EEPROM.commit();
    saveAnims();
}

// --- output ----------------------------------------------------------------------

static uint32_t lastMa = 0;  // the current the last frame asked for, for the service page

// Scales the frame by brightness, then down to the current limit.
static void show(uint8_t bright) {
    if (flashButton) {
        for (auto& c : fb) c = Rgb{120, 0, 0};
        flashButton--;
    }
    uint32_t sum = 0;
    for (auto& c : fb) {
        c = scale(c, bright);
        sum += c.r + c.g + c.b;
    }
    const uint32_t idle = LED_COUNT * kMaIdle;
    const uint32_t ma = sum * kMaPerChannel / 255 + idle;
    lastMa = min<uint32_t>(ma, cfg.maxMilliamps);
    uint8_t k = 255;
    if (ma > cfg.maxMilliamps) k = 255UL * (cfg.maxMilliamps - idle) / (ma - idle);
    for (int i = 0; i < LED_COUNT; i++) {
        const Rgb c = k == 255 ? fb[i] : scale(fb[i], k);
        strip.SetPixelColor(i, RgbColor(c.r, c.g, c.b));
    }
    strip.Show();
}

static bool timeValid() { return time(nullptr) > 1700000000; }

// --- where the time came from --------------------------------------------------------

enum TimeSource : uint8_t { kTimeNone, kTimePhone, kTimeNtp };
static const char* const kTimeSources[] = {"none", "phone", "ntp"};
static TimeSource timeSource = kTimeNone;
static uint32_t timeSetAt = 0;
static volatile bool ntpSynced = false;  // set by the SNTP task

static void onNtp(struct timeval*) { ntpSynced = true; }

// --- telling the phones that something changed by itself ----------------------------

static bool stateDirty = false;
static int dirtyFrom = -1;  // the connection that made the change and needs no word

static void changed(int from = -1) {
    dirtyFrom = !stateDirty ? from : from == dirtyFrom ? from : -1;
    stateDirty = true;
}

static void sendEvent(char code, int except) {
    const uint8_t e = code;
    for (const uint16_t conn : bleConnections())
        if (conn != except && phonesHas(bleIdentity(conn))) bleEvent(conn, &e, 1);
}

static void pollEvents() {
    static uint32_t sentAt = 0;
    if (!stateDirty || millis() - sentAt < 300) return;
    sentAt = millis();
    stateDirty = false;
    sendEvent(kEventState, dirtyFrom);
}

// --- a new phone waiting for a touch of the button ----------------------------------

static struct {
    bool active = false;
    uint16_t conn = 0;
    uint8_t id = 0;  // of the request to answer
    std::string phone, name;
    uint32_t until = 0;
} pairing;

// --- service mode: tests of the balls from the service page -------------------------
// Not saved: it ends when the page says so, or two minutes after it last asked,
// so a closed phone never leaves the clock in a test.

enum ServiceMode : uint8_t { kSvcOff, kSvcFill, kSvcBall, kSvcChase, kSvcCycle, kSvcCount };
static const char* const kSvcNames[kSvcCount] = {"off", "fill", "ball", "chase", "cycle"};
static constexpr uint32_t kServiceMs = 120000;
static struct {
    uint8_t mode = kSvcOff;
    Rgb colour{255, 255, 255};
    uint8_t ball = 0;
    uint8_t level = 80;
    uint16_t stepMs = 300;
    uint32_t until = 0;
} svc;

static int chaseBall(uint32_t ms) { return ms / svc.stepMs % LED_COUNT; }

// Draws the test instead of the clock; false when there is none.
static bool drawService(uint32_t ms) {
    if (svc.mode == kSvcOff) return false;
    if (int32_t(ms - svc.until) >= 0) {
        svc.mode = kSvcOff;
        return false;
    }
    static const Rgb kCycle[4] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 255}};
    for (int i = 0; i < LED_COUNT; i++) {
        switch (svc.mode) {
            case kSvcFill: fb[i] = svc.colour; break;
            case kSvcBall: fb[i] = i == svc.ball ? svc.colour : Rgb{0, 0, 0}; break;
            case kSvcChase: fb[i] = i == chaseBall(ms) ? svc.colour : Rgb{0, 0, 0}; break;
            default: fb[i] = kCycle[ms / 1000 % 4]; break;
        }
    }
    show(svc.level);
    return true;
}

static uint32_t frames = 0;  // since the last count, for the service page
static uint16_t fps = 0;

static void renderFrame() {
    frames++;
    if (otaActive()) {
        engineDrawUpdate(fb, otaProgress());
        show(80);
        return;
    }
    if (pairing.active) {
        engineDrawLabel(fb, "BT", millis() % 500 < 300 ? Rgb{40, 140, 255} : Rgb{6, 22, 40});
        show(100);
        return;
    }
    if (drawService(millis())) return;
    FrameInput in{};
    in.ms = millis();
    in.timeValid = timeValid();
    in.noNetwork = !netOnline();
    in.light = uint16_t(lightLevel);
    uint32_t at;
    in.weather = currentWeather(at);
    if (in.weather.valid && in.ms - at > kWeatherStaleMs) in.weather.valid = false;
    if (in.timeValid) {
        struct timeval tv;
        gettimeofday(&tv, nullptr);
        struct tm lt;
        localtime_r(&tv.tv_sec, &lt);
        in.hour = lt.tm_hour;
        in.minute = lt.tm_min;
        in.second = lt.tm_sec;
        in.milli = tv.tv_usec / 1000;
        in.utc = tv.tv_sec;
    }
    static bool wasNight = false;
    const bool night = in.timeValid && engineIsNight(cfg, in);
    if (night != wasNight) {
        wasNight = night;
        changed();
    }
    const uint8_t bright = engineRender(cfg, in, fb);
    if (fillRed) {
        engineDrawFill(fb, fillRed);
    } else if (confirmUntil) {
        const int32_t left = int32_t(confirmUntil - in.ms);
        engineDrawHold(fb, left > 0 ? uint16_t(uint64_t(left) * 65535 / kConfirmMs) : 0, in.ms, true);
    } else if (holdRing) {
        engineDrawHold(fb, holdRing, in.ms, false, !(netOnline() && netWebHome()));
    }
    show(holdRing || confirmUntil || fillRed ? max8(bright, 60) : bright);
}

// --- answering while the animation runs ---------------------------------------------

static uint32_t frameAt = 0;
static void frameIfDue() {
    const uint32_t now = millis();
    if (now - frameAt < 20) return;  // 50 fps
    frameAt = now;
    renderFrame();
}

// A long answer in pieces, with frames drawn in between: on a weak signal the
// page takes seconds to go out, and the clock must not stand still meanwhile.
static void sendSlowly(int status, const char* type, const uint8_t* data, size_t n) {
    server.setContentLength(n);
    server.send(status, type, "");
    WiFiClient client = server.client();
    for (size_t at = 0; at < n && client.connected();) {
        const size_t sent = client.write(data + at, min<size_t>(1024, n - at));
        if (!sent) break;
        at += sent;
        frameIfDue();
    }
}

static rpc::Reply jsonReply(const String& j) { return rpc::Reply(200, "application/json", j); }
static rpc::Reply badRequest(const char* why) { return rpc::Reply(400, "text/plain", why); }

// --- weather ----------------------------------------------------------------------

static bool jsonNumber(const String& s, const char* key, int from, float& out) {
    const int k = s.indexOf(key, from);
    if (k < 0) return false;
    out = s.substring(k + strlen(key)).toFloat();
    return true;
}

// open-meteo.com over plain HTTP: no TLS, which would need too much RAM.
static bool fetchWeather(float lat, float lon, Weather& out) {
    char url[160];
    snprintf(url, sizeof(url),
             "http://api.open-meteo.com/v1/forecast?latitude=%.3f&longitude=%.3f&current=temperature_2m,weather_code",
             lat, lon);
    WiFiClient client;
    HTTPClient http;
    http.setTimeout(5000);
    if (!http.begin(client, url)) return false;
    bool ok = false;
    if (http.GET() == HTTP_CODE_OK) {
        const String body = http.getString();
        const int cur = body.indexOf("\"current\":{");
        float t, code;
        if (cur >= 0 && jsonNumber(body, "\"temperature_2m\":", cur, t) && jsonNumber(body, "\"weather_code\":", cur, code)) {
            out = Weather{true, t, uint8_t(code)};
            ok = true;
            Serial.printf("weather: %.1f C, code %d\n", t, int(code));
        }
    }
    http.end();
    return ok;
}

// The request runs in its own task: DNS and a slow server can take seconds,
// and the animations must not stall meanwhile. The loop hands it the place
// and gets the result back under weatherMux.
static TaskHandle_t weatherTask = nullptr;
static portMUX_TYPE weatherMux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool weatherBusy = false;
static uint32_t weatherGen = 0;  // bumped when the place changes
static struct {
    float lat, lon;
    uint32_t gen;
} weatherJob;

static void weatherWorker(void*) {
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        Weather w{};
        const bool ok = fetchWeather(weatherJob.lat, weatherJob.lon, w);
        portENTER_CRITICAL(&weatherMux);
        if (ok) {
            weather = w;
            weatherAt = millis();
            if (weatherJob.gen == weatherGen) weatherDue = false;  // else the place changed: fetch again
        }
        weatherBusy = false;
        portEXIT_CRITICAL(&weatherMux);
    }
}

static void weatherSoon() {
    portENTER_CRITICAL(&weatherMux);
    weatherGen++;
    weatherDue = true;
    portEXIT_CRITICAL(&weatherMux);
    weatherTryAt = millis() - kWeatherRetryMs;
}

static void pollWeather() {
    const uint32_t now = millis();
    if (!cfg.weatherOn || !netOnline() || weatherBusy) return;
    if (!weatherTask && xTaskCreatePinnedToCore(weatherWorker, "weather", 8192, nullptr, 1, &weatherTask, 0) != pdPASS) {
        weatherTask = nullptr;
        return;
    }
    if (!weatherDue && now - weatherAt >= kWeatherEveryMs) weatherDue = true;
    if (weatherDue && now - weatherTryAt >= kWeatherRetryMs) {
        weatherTryAt = now;
        weatherJob = {cfg.lat, cfg.lon, weatherGen};
        weatherBusy = true;
        xTaskNotifyGive(weatherTask);
    }
}

static Weather currentWeather(uint32_t& at) {
    portENTER_CRITICAL(&weatherMux);
    const Weather w = weather;
    at = weatherAt;
    portEXIT_CRITICAL(&weatherMux);
    return w;
}

// --- scenes ------------------------------------------------------------------------

// The next saved scene after the current one. Switching by itself passes
// over the animations without the time, so the clock never hides it for
// long; the button steps through all of them.
static bool applyNextScene(bool timeOnly = false) {
    if (!cfg.sceneMask) return false;
    for (int k = 1; k <= kSceneCount; k++) {
        const uint8_t s = (playlistScene + k) % kSceneCount;
        if ((cfg.sceneMask >> s & 1) && !(timeOnly && cfg.scenes[s].style == kStyleHidden)) {
            playlistScene = s;
            cfg.look = cfg.scenes[s];
            return true;
        }
    }
    return false;
}

static void pollPlaylist() {
    const uint32_t now = millis();
    if (!cfg.playlist || !cfg.sceneMask) {
        playlistAt = now;
        return;
    }
    if (now - playlistAt >= uint32_t(cfg.playlist) * 60000UL) {
        playlistAt = now;
        if (applyNextScene(true)) changed();  // not saved: the flash would wear out
    }
}

// --- web -------------------------------------------------------------------------------

static void appendList(String& j, const char* key, const char* const* names, int n) {
    j += '"';
    j += key;
    j += F("\":[");
    for (int i = 0; i < n; i++) {
        if (i) j += ',';
        j += '"';
        j += names[i];
        j += '"';
    }
    j += ']';
}

static rpc::Reply handleMeta(const rpc::Request&) {
    String j;
    j.reserve(6400);
    j += '{';
    appendList(j, "backs", kBackNames, kBackCount);
    j += ',';
    appendList(j, "pals", kPaletteNames, PALETTE_COUNT);
    j += ',';
    appendList(j, "fonts", kFontNames, kFontCount);
    j += ',';
    appendList(j, "styles", kStyleNames, kStyleCount);
    j += ',';
    appendList(j, "trans", kTransNames, kTransCount);
    j += ',';
    appendList(j, "chimes", kChimeNames, kChimeCount);
    j += ',';
    appendList(j, "nights", kNightNames, kNightCount);
    j += ',';
    appendList(j, "mixKinds", kMixKindNames, kMixKindCount);
    j += ',';
    appendList(j, "blends", kBlendNames, kBlendCount);
    // palette colours for the swatches on the page: 16 x "rrggbb" each
    j += F(",\"palettes\":[");
    for (int p = 0; p < PALETTE_COUNT; p++) {
        if (p) j += ',';
        j += '"';
        char hex[7];
        for (int k = 0; k < 16; k++) {
            snprintf(hex, sizeof(hex), "%06x", unsigned(kPalettes[p][k]));
            j += hex;
        }
        j += '"';
    }
    j += ']';
    // what the page needs to draw previews the way the clock does: each
    // ball's place (half-pitch column, row), the diagonal grid of the digits
    // and the fonts
    j += F(",\"balls\":[");
    for (int i = 0; i < LED_COUNT; i++) {
        if (i) j += ',';
        j += gGx[i];
        j += ',';
        j += gRow[i];
    }
    j += F("],\"diag\":[");
    for (int y = 0; y < DIAG_H; y++)
        for (int x = 0; x < DIAG_W; x++) {
            if (x || y) j += ',';
            j += kDiag[y][x];
        }
    j += F("],\"glyphs\":[");
    for (int f = 0; f < kFontCount; f++) {
        if (f) j += ',';
        j += F("{\"w\":");
        j += kFonts[f].width;
        j += F(",\"colon\":");
        j += kFonts[f].colonX2;
        j += F(",\"g\":[");
        for (int d = 0; d < 10; d++)
            for (int c = 0; c < 4; c++) {
                if (d || c) j += ',';
                j += kFonts[f].glyph[d][c];
            }
        j += F("]}");
    }
    j += F("]}");
    return jsonReply(j);
}

static rpc::Reply handleState(const rpc::Request&) {
    String j;
    j.reserve(2400);
    j += '{';
    for (int i = 0; i < kFieldCount; i++) {
        j += '"';
        j += kFields[i].name;
        j += F("\":");
        j += fieldGet(cfg, kFields[i]);
        j += ',';
    }
    j += F("\"scenes\":");
    j += cfg.sceneMask;
    // the saved scene the clock shows now (-1: none matches) and every saved
    // look as its 12 bytes in Look order, for the scene tiles on the page
    static_assert(sizeof(Look) == 12, "Look is sent byte by byte");
    int current = -1;
    for (int s = 0; s < kSceneCount && current < 0; s++)
        if ((cfg.sceneMask >> s & 1) && !memcmp(&cfg.scenes[s], &cfg.look, sizeof(Look))) current = s;
    j += F(",\"scene\":");
    j += current;
    j += F(",\"looks\":[");
    for (int s = 0; s < kSceneCount; s++) {
        if (s) j += ',';
        if (!(cfg.sceneMask >> s & 1)) {
            j += F("null");
            continue;
        }
        const uint8_t* b = reinterpret_cast<const uint8_t*>(&cfg.scenes[s]);
        j += '[';
        for (size_t k = 0; k < sizeof(Look); k++) {
            if (k) j += ',';
            j += b[k];
        }
        j += ']';
    }
    j += F("],\"names\":[");
    for (int s = 0; s < kSceneCount; s++) {
        if (s) j += ',';
        j += '"';
        j += sceneNames[s];
        j += '"';
    }
    j += F("],\"animRev\":");
    j += animRev;
    j += F(",\"version\":\"");
    j += kVersion;
    j += F("\",\"ip\":\"");
    j += WiFi.localIP().toString();
    j += '"';
    j += F(",\"rssi\":");
    j += WiFi.RSSI();
    j += F(",\"uptime\":");
    j += millis() / 1000;
    j += F(",\"wifiRetries\":");
    j += netRetries();
    j += F(",\"wifi\":{\"saved\":");
    j += netSaved() ? F("true") : F("false");
    j += F(",\"ssid\":");
    jsonString(j, netSsid());
    j += F(",\"status\":\"");
    j += netStatus();
    j += F("\",\"reason\":\"");
    j += netReason();
    j += F("\",\"rssi\":");
    j += netOnline() ? WiFi.RSSI() : 0;
    j += F(",\"ip\":\"");
    if (netOnline()) j += WiFi.localIP().toString();
    j += F("\"},\"weatherNeedsWifi\":");
    j += netOnline() ? F("false") : F("true");
    j += F(",\"timeSource\":\"");
    j += kTimeSources[timeSource];
    j += F("\",\"timeSetAgo\":");
    j += timeSource == kTimeNone ? 0 : (millis() - timeSetAt) / 1000;
    j += F(",\"ap\":{\"on\":");
    j += apOn() ? F("true") : F("false");
    j += F(",\"ssid\":\"");
    j += apSsid();
    j += F("\",\"password\":\"");
    if (apOn()) j += apPassword();
    j += F("\",\"clients\":");
    j += apClients();
    j += F("},\"webHome\":");
    j += netWebHome() ? F("true") : F("false");
    j += F(",\"ble\":{\"phones\":");
    j += phonesCount();
    j += '}';
    j += F(",\"light\":");
    j += int(lightLevel);
    j += F(",\"lat\":");
    j += String(cfg.lat, 3);
    j += F(",\"lon\":");
    j += String(cfg.lon, 3);
    j += F(",\"tz\":\"");
    j += cfg.tz;
    j += F("\",\"place\":\"");
    j += cfg.place;
    j += F("\",\"time\":\"");
    if (timeValid()) {
        time_t now = time(nullptr);
        char buf[8];
        strftime(buf, sizeof(buf), "%H:%M", localtime(&now));
        j += buf;
    }
    j += F("\",\"weather\":");
    uint32_t at;
    const Weather w = currentWeather(at);
    if (w.valid) {
        j += F("{\"temp\":");
        j += String(w.temp, 1);
        j += F(",\"code\":");
        j += w.code;
        j += F(",\"age\":");
        j += (millis() - at) / 60000;
        j += '}';
    } else {
        j += F("null");
    }
    j += '}';
    return jsonReply(j);
}

static void setZone(String tz) {
    tz.trim();
    // goes into the JSON state as is, so no quotes or backslashes
    if (!tz.length() || tz.length() >= sizeof(cfg.tz) || tz.indexOf('"') >= 0 || tz.indexOf('\\') >= 0) return;
    strlcpy(cfg.tz, tz.c_str(), sizeof(cfg.tz));
    setenv("TZ", cfg.tz, 1);
    tzset();
}

static rpc::Reply handleSet(const rpc::Request& r) {
    for (int i = 0; i < kFieldCount; i++) {
        const Field& f = kFields[i];
        if (r.has(f.name)) fieldSet(cfg, f, r.num(f.name));
    }
    if (cfg.brightMin > cfg.brightMax) std::swap(cfg.brightMin, cfg.brightMax);
    sanitizeLook(cfg.look);  // back between the built-in and the own animations
    if (r.has("lat") || r.has("lon")) {
        if (r.has("lat")) cfg.lat = constrain(r.real("lat"), -90.0f, 90.0f);
        if (r.has("lon")) cfg.lon = constrain(r.real("lon"), -180.0f, 180.0f);
        weatherSoon();
    }
    if (r.has("weatherOn")) weatherSoon();
    if (r.has("tz")) setZone(r.arg("tz").c_str());
    if (r.has("place")) {
        String p = r.arg("place").c_str();
        p.trim();
        // also goes into the JSON as is: no quotes, backslashes or control bytes
        bool ok = p.length() < sizeof(cfg.place);
        for (unsigned i = 0; ok && i < p.length(); i++) ok = uint8_t(p[i]) >= 0x20 && p[i] != '"' && p[i] != '\\';
        if (ok) strlcpy(cfg.place, p.c_str(), sizeof(cfg.place));
    }
    saveLater();
    return handleState(r);
}

// --- own animations in requests: bytes as hex, so they pass in a form and in JSON ------

static void appendHex(String& j, const void* data, size_t n) {
    static const char kHex[] = "0123456789abcdef";
    const uint8_t* b = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < n; i++) {
        j += kHex[b[i] >> 4];
        j += kHex[b[i] & 15];
    }
}

static bool parseHex(const std::string& s, void* data, size_t n) {
    if (s.length() != n * 2) return false;
    uint8_t* b = static_cast<uint8_t*>(data);
    for (size_t i = 0; i < 2 * n; i++) {
        const char c = s[i];
        const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return false;
        b[i / 2] = i % 2 ? b[i / 2] << 4 | d : d;
    }
    return true;
}

static void appendHexList(String& j, const void* items, size_t size, const bool* used, int n) {
    j += '[';
    for (int k = 0; k < n; k++) {
        if (k) j += ',';
        if (!used[k]) {
            j += F("null");
            continue;
        }
        j += '"';
        appendHex(j, static_cast<const uint8_t*>(items) + k * size, size);
        j += '"';
    }
    j += ']';
}

// {"rev":n,"mix":["hex" or null, ...],"paint":[...]}
static rpc::Reply handleAnims(const rpc::Request&) {
    String j;
    j.reserve(64 + kMixSlots * (2 * sizeof(Mix) + 3) + kPaintSlots * (2 * sizeof(Paint) + 3) + kUserPals * (2 * sizeof(UserPal) + 3));
    j += F("{\"rev\":");
    j += animRev;
    j += F(",\"mix\":");
    appendHexList(j, mixes, sizeof(Mix), mixUsed, kMixSlots);
    j += F(",\"paint\":");
    appendHexList(j, paints, sizeof(Paint), paintUsed, kPaintSlots);
    j += F(",\"pal\":");
    appendHexList(j, userPals, sizeof(UserPal), palUsed, kUserPals);
    j += '}';
    return jsonReply(j);
}

// The look and the scenes that showed a deleted animation fall back to the plain time.
static void forgetBack(uint8_t back) {
    auto fix = [back](Look& l) {
        if (l.back != back) return;
        l.back = kBackNone;
        if (l.style == kStyleHidden) l.style = kStyleSolid;
    };
    fix(cfg.look);
    for (auto& s : cfg.scenes) fix(s);
}

// slot = 0..3 and data = the Mix as hex, or op = clear. Written to flash with
// the next deferred save, so dragging a slider does not wear it.
static rpc::Reply handleMix(const rpc::Request& r) {
    const int k = r.has("slot") ? r.num("slot") : -1;
    if (k < 0 || k >= kMixSlots) return badRequest("bad slot");
    if (r.arg("op") == "clear") {
        mixUsed[k] = false;
        engineSetMix(k, nullptr);
        forgetBack(kBackMix + k);
    } else {
        Mix m;
        if (!parseHex(r.arg("data"), &m, sizeof(m))) return badRequest("bad data");
        sanitizeMix(m);
        mixes[k] = m;
        mixUsed[k] = true;
        engineSetMix(k, &mixes[k]);
    }
    mixDirty |= 1 << k;
    animRev++;
    saveLater();
    return rpc::Reply();
}

// An own palette: slot and data = the UserPal as hex, or op = clear. Looks,
// scenes and layers in a deleted one take the first palette.
static rpc::Reply handlePal(const rpc::Request& r) {
    const int k = r.has("slot") ? r.num("slot") : -1;
    if (k < 0 || k >= kUserPals) return badRequest("bad slot");
    if (r.arg("op") == "clear") {
        palUsed[k] = false;
        engineSetPalette(k, nullptr);
        const uint8_t pal = kPalBuiltIn + k;
        if (cfg.look.pal == pal) cfg.look.pal = 0;
        for (auto& s : cfg.scenes)
            if (s.pal == pal) s.pal = 0;
        for (int m = 0; m < kMixSlots; m++)
            for (auto& l : mixes[m].layer)
                if (mixUsed[m] && l.pal == pal) {
                    l.pal = 0;
                    mixDirty |= 1 << m;
                }
    } else {
        UserPal u;
        if (!parseHex(r.arg("data"), &u, sizeof(u))) return badRequest("bad data");
        sanitizeUserPal(u);
        userPals[k] = u;
        palUsed[k] = true;
        engineSetPalette(k, userPals[k].colours);
    }
    palDirty |= 1 << k;
    animRev++;
    saveLater();
    return rpc::Reply();
}

// The same for a painted one: slot and data = the Paint as hex, or op = clear.
static rpc::Reply handlePaint(const rpc::Request& r) {
    const int k = r.has("slot") ? r.num("slot") : -1;
    if (k < 0 || k >= kPaintSlots) return badRequest("bad slot");
    if (r.arg("op") == "clear") {
        paintUsed[k] = false;
        engineSetPaint(k, nullptr);
        forgetBack(kBackPaint + k);
    } else {
        static Paint p;  // 2 KB: not on the stack
        if (!parseHex(r.arg("data"), &p, sizeof(p))) return badRequest("bad data");
        sanitizePaint(p);
        paints[k] = p;
        paintUsed[k] = true;
        engineSetPaint(k, &paints[k]);
    }
    paintDirty |= 1 << k;
    animRev++;
    saveLater();
    return rpc::Reply();
}

// POST mode = off | fill | ball | chase | cycle, c = rrggbb, i = ball, level,
// step = ms a ball in the chase; any call keeps a running test on. Answers
// with what the service page shows about the clock.
static rpc::Reply handleService(const rpc::Request& r) {
    if (r.method == "POST") {
        const std::string& m = r.arg("mode");
        for (int k = 0; k < kSvcCount; k++)
            if (m == kSvcNames[k]) svc.mode = k;
        if (r.has("c")) {
            const uint32_t c = strtoul(r.arg("c").c_str(), nullptr, 16);
            svc.colour = Rgb{uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c)};
        }
        if (r.has("i")) svc.ball = constrain(r.num("i"), 0, LED_COUNT - 1);
        if (r.has("level")) svc.level = constrain(r.num("level"), 1, 255);
        if (r.has("step")) svc.stepMs = constrain(r.num("step"), 40, 2000);
    }
    svc.until = millis() + kServiceMs;
    const uint32_t now = millis();
    String j;
    j.reserve(420);
    j += F("{\"mode\":\"");
    j += kSvcNames[svc.mode];
    j += F("\",\"ball\":");
    j += svc.mode == kSvcChase ? chaseBall(now) : svc.ball;
    j += F(",\"leds\":");
    j += LED_COUNT;
    j += F(",\"ma\":");
    j += lastMa;
    j += F(",\"maxMa\":");
    j += cfg.maxMilliamps;
    j += F(",\"light\":");
    j += int(lightLevel);
    j += F(",\"heap\":");
    j += ESP.getFreeHeap();
    j += F(",\"minHeap\":");
    j += ESP.getMinFreeHeap();
    j += F(",\"fps\":");
    j += fps;
    j += F(",\"cpu\":");
    j += getCpuFrequencyMhz();
    j += F(",\"reset\":");
    j += int(esp_reset_reason());
    j += F(",\"sketch\":");
    j += ESP.getSketchSize();
    j += F(",\"sketchFree\":");
    j += ESP.getFreeSketchSpace();
    j += F(",\"fsUsed\":");
    j += filesOk ? LittleFS.usedBytes() : 0;
    j += F(",\"fsTotal\":");
    j += filesOk ? LittleFS.totalBytes() : 0;
    j += F(",\"rssi\":");
    j += WiFi.RSSI();
    j += F(",\"channel\":");
    j += WiFi.channel();
    j += F(",\"uptime\":");
    j += now / 1000;
    j += F(",\"version\":\"");
    j += kVersion;
    j += F("\"}");
    return jsonReply(j);
}

// op = save | load | clear, slot = 0..7
static rpc::Reply handleScene(const rpc::Request& r) {
    const int slot = r.num("slot");
    const std::string& op = r.arg("op");
    if (slot < 0 || slot >= kSceneCount) return badRequest("bad slot");
    if (op == "save") {
        if (r.has("name")) setSceneName(slot, r.arg("name").c_str());
        else if (!(cfg.sceneMask >> slot & 1)) setSceneName(slot, "");  // a new scene starts unnamed
        cfg.scenes[slot] = cfg.look;
        cfg.sceneMask |= 1 << slot;
    } else if (op == "name") {
        setSceneName(slot, r.arg("name").c_str());
    } else if (op == "load" && (cfg.sceneMask >> slot & 1)) {
        cfg.look = cfg.scenes[slot];
        playlistScene = slot;
        playlistAt = millis();
    } else if (op == "clear") {
        cfg.sceneMask &= ~(1 << slot);
        setSceneName(slot, "");
    }
    saveLater();
    return handleState(r);
}

static rpc::Reply handleChime(const rpc::Request&) {
    engineChimeNow(millis());
    return rpc::Reply();
}

static rpc::Reply handleTrans(const rpc::Request&) {
    engineTransNow();
    return rpc::Reply();
}

// Forgets the network and the phones; the access point's password stays.
static void forgetEverything() {
    phonesClear();
    bleForgetAll();
    netForget();
    netSetWebHome(false);
}

// wifi=1 also forgets the network and the phones; the clock restarts either
// way, so every setting takes effect from a clean start
static rpc::Reply handleReset(const rpc::Request& r) {
    static bool all = false;
    all = r.arg("wifi") == "1";
    defaultSettings(cfg);
    memset(sceneNames, 0, sizeof(sceneNames));
    namesDirty = true;
    saveSettings();
    rpc::Reply reply;
    reply.after = [] {
        delay(300);  // let the reply go out
        if (all) forgetEverything();
        ESP.restart();
    };
    return reply;
}

// --- phones, time and Wi-Fi ----------------------------------------------------------

static bool admitted(const rpc::Request& r) { return r.peer < 0 || phonesHas(bleIdentity(r.peer)); }

static rpc::Reply handleHello(const rpc::Request& r) {
    String j = F("{\"name\":\"BallClock\",\"version\":\"");
    j += kVersion;
    j += F("\",\"proto\":");
    j += kProto;
    j += F(",\"paired\":");
    j += admitted(r) ? F("true") : F("false");
    j += F(",\"timeValid\":");
    j += timeValid() ? F("true") : F("false");
    j += F(",\"timeSource\":\"");
    j += kTimeSources[timeSource];
    j += F("\"}");
    return jsonReply(j);
}

static uint32_t unixNow() { return timeValid() ? uint32_t(time(nullptr)) : 0; }

// Answered once the button is touched, or with 403 when it is not in time.
static rpc::Reply handlePair(const rpc::Request& r) {
    const std::string phone = bleIdentity(r.peer);
    if (phone.empty()) return rpc::Reply(403, "", "");
    if (phonesHas(phone)) return rpc::Reply(200, "", "");
    if (pairing.active && pairing.conn != r.peer) return rpc::Reply(503, "text/plain", "another phone is waiting");
    pairing.active = true;
    pairing.conn = r.peer;
    pairing.id = r.id;
    pairing.phone = phone;
    pairing.name = r.arg("name");
    std::string clean;
    for (const char c : pairing.name)
        if (uint8_t(c) >= 32 && c != '"' && c != '\\') clean += c;
    pairing.name = clean;
    pairing.until = millis() + kPairMs;
    engineHideText();
    rpc::Reply later;
    later.status = 0;
    return later;
}

static void admitPhone() {
    pairing.active = false;
    const std::string dropped = phonesAdd(pairing.phone, pairing.name, unixNow());
    if (!dropped.empty()) bleForget(dropped);
    bleReply(pairing.conn, pairing.id, rpc::Reply(200, "", ""));
    changed(pairing.conn);
}

static void pollPairing() {
    if (!pairing.active || int32_t(millis() - pairing.until) < 0) return;
    pairing.active = false;
    static std::string refused;
    refused = pairing.phone;
    rpc::Reply no(403, "", "");
    no.after = [] { bleForget(refused); };  // its bond: nothing of it is kept
    bleReply(pairing.conn, pairing.id, no);
}

// GET: the admitted phones. POST op=forget&id=.. or op=forgetAll.
static rpc::Reply handlePhones(const rpc::Request& r) {
    static std::vector<std::string> bonds;  // to drop once the reply has gone
    const std::string me = bleIdentity(r.peer);
    if (r.method == "POST") {
        if (r.arg("op") == "forget") {
            const std::string& id = r.arg("id");
            if (phonesHas(id)) bonds.push_back(id);
            phonesForget(id);
        } else if (r.arg("op") == "forgetAll") {
            phonesClear();
            bonds.push_back("");
        }
    }
    String j = F("{\"phones\":");
    j += phonesJson(me);
    j += '}';
    rpc::Reply reply = jsonReply(j);
    reply.after = [] {
        for (const auto& id : bonds) {
            if (id.empty()) bleForgetAll();
            else bleForget(id);
        }
        bonds.clear();
    };
    return reply;
}

// t = unix seconds, ms = 0..999, tz = POSIX rule (optional).
static rpc::Reply handleTime(const rpc::Request& r) {
    const long long t = atoll(r.arg("t").c_str());
    if (t < 1700000000LL || t > 4000000000LL) return badRequest("bad time");
    if (r.has("tz")) {
        setZone(r.arg("tz").c_str());
        saveLater();
    }
    const bool ignored = timeSource == kTimeNtp && millis() - timeSetAt < kNtpTrustMs;
    if (!ignored) {
        const long ms = constrain(r.num("ms"), 0L, 999L);
        const struct timeval tv = {time_t(t), suseconds_t(ms * 1000)};
        settimeofday(&tv, nullptr);
        timeSource = kTimePhone;
        timeSetAt = millis();
    }
    return jsonReply(ignored ? F("{\"ignored\":true}") : F("{\"ignored\":false}"));
}

static rpc::Reply handleScan(const rpc::Request&) { return jsonReply(netScan()); }

// ssid=&pass= joins and stores a network, forget=1 drops it. Done after the
// reply: this very request may have come over the network being changed.
static rpc::Reply handleWifi(const rpc::Request& r) {
    static String name, pass;
    static bool forget = false;
    forget = r.arg("forget") == "1";
    name = r.arg("ssid").c_str();
    pass = r.arg("pass").c_str();
    if (!forget && (!name.length() || name.length() > 32)) return badRequest("bad network name");
    if (!forget && pass.length() && (pass.length() < 8 || pass.length() > 63)) return badRequest("bad password");
    rpc::Reply reply;
    reply.after = [] {
        delay(100);
        if (forget) netForget();
        else netConnect(name, pass);
        changed();
    };
    return reply;
}

// on=1 opens the backup access point, on=0 closes it.
static rpc::Reply handleAp(const rpc::Request& r) {
    rpc::Reply reply;
    if (r.arg("on") == "1") {
        reply.after = [] { apOpen(); };
    } else {
        reply.after = [] {
            delay(200);
            apClose();
        };
    }
    return reply;
}

// on=1 shows the settings page on the home network too, on=0 stops that.
static rpc::Reply handleWeb(const rpc::Request& r) {
    netSetWebHome(r.arg("on") == "1");
    return rpc::Reply();
}

static rpc::Reply handleOtaBegin(const rpc::Request& r) {
    const char* why = otaBegin(r.peer, strtoul(r.arg("size").c_str(), nullptr, 10), r.arg("sha256"));
    if (why) return rpc::Reply(422, "text/plain", why);
    sendEvent(kEventUpdate, r.peer);
    String j = F("{\"chunk\":");
    j += kOtaChunk;
    j += F(",\"window\":");
    j += kOtaWindow;
    j += '}';
    return jsonReply(j);
}

static rpc::Reply handleOtaEnd(const rpc::Request& r) {
    if (!otaActive() || otaConn() != r.peer) return rpc::Reply(422, "text/plain", "no update is running");
    const char* why = otaEnd();
    if (why) return rpc::Reply(422, "text/plain", why);
    engineDrawUpdate(fb, 65535);
    show(80);
    rpc::Reply reply(200, "", "");
    reply.after = [] {
        Serial.println("update: done, restarting");
        delay(300);
        ESP.restart();
    };
    return reply;
}

// --- routes ----------------------------------------------------------------------------

enum : uint8_t {
    kAnyone = 1,   // answered for a phone not admitted yet
    kBleOnly = 2,  // not offered over HTTP
};
struct Route {
    const char* path;
    const char* method;  // nullptr: any
    rpc::Reply (*handle)(const rpc::Request&);
    uint8_t flags;
};
static const Route kRoutes[] = {
    {"/api/hello", nullptr, handleHello, kAnyone},
    {"/api/pair", "POST", handlePair, kAnyone | kBleOnly},
    {"/api/phones", nullptr, handlePhones, kBleOnly},
    {"/api/meta", nullptr, handleMeta, 0},
    {"/api/state", nullptr, handleState, 0},
    {"/api/service", nullptr, handleService, 0},
    {"/api/set", "POST", handleSet, 0},
    {"/api/scene", "POST", handleScene, 0},
    {"/api/anims", nullptr, handleAnims, 0},
    {"/api/mix", "POST", handleMix, 0},
    {"/api/paint", "POST", handlePaint, 0},
    {"/api/pal", "POST", handlePal, 0},
    {"/api/chime", "POST", handleChime, 0},
    {"/api/trans", "POST", handleTrans, 0},
    {"/api/reset", "POST", handleReset, 0},
    {"/api/time", "POST", handleTime, 0},
    {"/api/wifi/scan", nullptr, handleScan, 0},
    {"/api/wifi", "POST", handleWifi, 0},
    {"/api/ap", "POST", handleAp, 0},
    {"/api/web", "POST", handleWeb, 0},
    {"/api/ota/begin", "POST", handleOtaBegin, kBleOnly},
    {"/api/ota/end", "POST", handleOtaEnd, kBleOnly},
};

static rpc::Reply bleRequest(const rpc::Request& r) {
    const Route* route = nullptr;
    for (const Route& x : kRoutes)
        if (r.path == x.path && (!x.method || r.method == x.method)) route = &x;
    if (!route) return rpc::Reply(404, "text/plain", "Not found");
    if (otaActive() && r.path != "/api/ota/end") return rpc::Reply(503, "text/plain", "updating");
    const std::string phone = bleIdentity(r.peer);
    if (phonesHas(phone)) phonesSeen(phone, unixNow());
    else if (!(route->flags & kAnyone)) return rpc::Reply(401, "", "");
    rpc::Reply reply = route->handle(r);
    if (r.method == "POST" && reply.status && reply.status < 300 && r.path != "/api/service") changed(r.peer);
    return reply;
}

static void bleGone(uint16_t conn) {
    if (pairing.active && pairing.conn == conn) {  // gone before the touch: no bond is kept
        pairing.active = false;
        bleForget(pairing.phone);
    }
    if (otaActive() && otaConn() == conn) otaAbort();
}

// The page and its API over Wi-Fi: always on the backup network, on the home
// network only when switched on.
static bool webAllowed() {
    return netWebHome() || (apOn() && server.client().localIP() == WiFi.softAPIP());
}

static bool refuseWeb() {
    if (webAllowed()) return false;
    server.send(403, F("text/plain"), F("the page is switched off on this network"));
    return true;
}

static void serveHttp(const Route& route) {
    if (refuseWeb()) return;
    apTouch();
    if (otaActive()) return server.send(503, F("text/plain"), F("updating"));
    rpc::Request r;
    r.method = server.method() == HTTP_POST ? "POST" : "GET";
    r.path = route.path;
    for (int i = 0; i < server.args(); i++) r.params.emplace_back(server.argName(i).c_str(), server.arg(i).c_str());
    const rpc::Reply reply = route.handle(r);
    if (r.method == "POST" && reply.status < 300 && r.path != "/api/service") changed();
    if (reply.body.length())
        sendSlowly(reply.status, reply.type, reinterpret_cast<const uint8_t*>(reply.body.c_str()), reply.body.length());
    else
        server.send(reply.status);
    if (reply.after) reply.after();
}

// --- firmware update ----------------------------------------------------------------

static String updateError;

// The upload arrives in chunks inside handleClient(), so the loop does not
// run meanwhile: each chunk draws the progress itself.
static void handleUpload() {
    static uint32_t drawnAt = 0;
    HTTPUpload& up = server.upload();
    if (!webAllowed()) return;  // handleUpdateDone() says why
    apTouch();
    if (otaActive()) {  // one update at a time
        updateError = "an update is already coming over Bluetooth";
        return;
    }
    if (up.status == UPLOAD_FILE_START) {
        sendEvent(kEventUpdate, -1);
        updateError = "";
        Serial.printf("update: %s\n", up.filename.c_str());
        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) updateError = Update.errorString();
    } else if (up.status == UPLOAD_FILE_WRITE) {
        if (updateError.isEmpty() && Update.write(up.buf, up.currentSize) != up.currentSize)
            updateError = Update.errorString();  // a wrong file fails here on its first byte
        const uint32_t now = millis();
        if (now - drawnAt >= 40) {
            drawnAt = now;
            const uint32_t total = max(server.clientContentLength(), 1);
            engineDrawUpdate(fb, uint16_t(min<uint32_t>(uint64_t(Update.progress()) * 65535 / total, 65535)));
            show(80);
        }
    } else if (up.status == UPLOAD_FILE_END) {
        if (updateError.isEmpty() && !Update.end(true)) updateError = Update.errorString();
        if (updateError.isEmpty()) {
            engineDrawUpdate(fb, 65535);
            show(80);
        }
    } else if (up.status == UPLOAD_FILE_ABORTED) {
        Update.abort();
        updateError = "the upload stopped";
    }
}

static void handleUpdateDone() {
    if (refuseWeb()) return;
    if (otaActive()) return server.send(503, F("text/plain"), F("an update is already coming over Bluetooth"));
    const bool ok = updateError.isEmpty() && Update.isFinished();
    server.sendHeader("Connection", "close");
    if (!ok) {
        if (Update.isRunning()) Update.abort();
        server.send(500, F("text/plain"), updateError.isEmpty() ? String(F("the file did not arrive whole")) : updateError);
        return;
    }
    server.send(200, F("text/plain"), F("OK"));
    Serial.println("update: done, restarting");
    delay(500);  // let the reply go out
    ESP.restart();
}

// Scrolls the address to type in a browser where ballclock.local does not
// open (some Android browsers, routers that drop multicast).
static void showIp() {
    String ip = "-";
    if (netOnline()) ip = WiFi.localIP().toString();
    engineShowText(ip.c_str(), millis());
}

// The backup network's address and password; its name is BallClock-XXXX.
static void showAp() {
    String text = WiFi.softAPIP().toString();
    text += F("  PASS ");
    text += apPassword();
    engineShowText(text.c_str(), millis());
}

static bool serverUp = false;

static void addRoutes() {
    server.on("/", [] {
        if (refuseWeb()) return;
        apTouch();
        // never kept by the browser: after an update the page must match the firmware
        server.sendHeader("Cache-Control", "no-store");
        server.sendHeader("Content-Encoding", "gzip");
        sendSlowly(200, "text/html", kPageGz, sizeof(kPageGz));
    });
    for (const Route& route : kRoutes) {
        if (route.flags & kBleOnly) continue;
        const Route* p = &route;
        const HTTPMethod method = route.method ? HTTP_POST : HTTP_ANY;
        server.on(route.path, method, [p] { serveHttp(*p); });
    }
    // the update form is on the settings page; old links to /update land there
    server.on("/update", HTTP_GET, [] {
        if (refuseWeb()) return;
        server.sendHeader("Location", "/#update");
        server.send(302);
    });
    server.on("/update", HTTP_POST, handleUpdateDone, handleUpload);
}

// Listens only while somebody may use it; ballclock.local names the clock only
// when the page is on the home network.
static void pollWeb() {
    static bool routed = false, named = false;
    const bool home = netOnline() && netWebHome();
    const bool wanted = home || apOn();
    if (wanted != serverUp) {
        serverUp = wanted;
        if (!wanted) {
            server.stop();
        } else {
            if (!routed) addRoutes();
            routed = true;
            server.begin();
        }
    }
    if (serverUp) server.handleClient();
    if (home != named) {
        named = home;
        if (home) {
            MDNS.begin(kHostname);
            MDNS.addService("http", "tcp", 80);
        } else {
            MDNS.end();
        }
    }
}

// The network side of the loop: joining, the access point, the web server and
// the clock's own time.
static void pollNetwork() {
    static bool wasOnline = false, wasAp = false;
    static uint32_t seenRev = 0, apShownAt = 0;
    netLoop(phonesCount() > 0);
    if (netOnline() && !wasOnline) {
        configTzTime(cfg.tz, "pool.ntp.org", "time.google.com");
        Serial.printf("online: %s\n", WiFi.localIP().toString().c_str());
    }
    wasOnline = netOnline();
    pollWeb();
    // the access point says its address on the clock: once as it opens, and
    // again now and then while it waits for someone with no time to show
    const uint32_t now = millis();
    if (apOn() && (!wasAp || (!timeValid() && !apClients() && !engineTextOn() && now - apShownAt >= 45000))) {
        showAp();
        apShownAt = now;
    }
    wasAp = apOn();
    if (netRevision() != seenRev) {
        seenRev = netRevision();
        changed();
    }
    if (ntpSynced) {
        ntpSynced = false;
        const bool news = timeSource != kTimeNtp;
        timeSource = kTimeNtp;
        timeSetAt = now;
        if (news) changed();
    }
}

// --- button ---------------------------------------------------------------------------

static void nextBackground() {
    cfg.look.back = (cfg.look.back + 1) % kBackCount;
    engineShowIndex(cfg.look.back, kBackCount, millis());
    saveLater();
    changed();
}

// Next saved scene, with dots on the bottom row saying which of them it is.
static bool stepScene() {
    if (!applyNextScene()) return false;
    const uint16_t below = cfg.sceneMask & ((1 << playlistScene) - 1);
    engineShowIndex(__builtin_popcount(below), __builtin_popcount(cfg.sceneMask), millis());
    saveLater();
    changed();
    return true;
}

// Level read at boot: a TTP223 idles LOW unless its pad A is bridged, a
// plain button to GND idles HIGH on the pull-up; the other level is a press.
static int buttonIdle = HIGH;

static void forgetByButton() {
    flashButton = 40;
    for (int i = 0; i < 40; i++) show(255), delay(20);
    forgetEverything();
    ESP.restart();
}

static void pollButton() {
    // armed after the first release since boot, so a stuck or misread
    // button never wipes the Wi-Fi settings
    static bool down = false, pending = false, armed = false, held = false, confirming = false;
    static uint32_t since = 0, releasedAt = 0;
    const bool pressed = digitalRead(kButtonPin) != buttonIdle;
    if (!pressed) armed = true;
    if (!armed) return;
    const uint32_t now = millis();
    // a touch while "BT" blinks admits the phone and does nothing else
    static bool swallow = false;
    if (pairing.active && pressed && !down && !swallow) {
        admitPhone();
        swallow = true;
        pending = false;
    }
    if (swallow) {
        swallow = pressed;
        return;
    }
    // no second hold started in time: cancelled
    if (confirmUntil && !down && int32_t(now - confirmUntil) >= 0) confirmUntil = 0;
    if (pressed && !down) {
        down = true;
        since = now;
        held = false;
        confirming = confirmUntil != 0;
        confirmUntil = 0;
    } else if (pressed && down) {
        const uint32_t t = now - since;
        if (confirming) {  // the second hold: fill red, then forget Wi-Fi
            if (t >= kFillMs) {
                fillRed = 0;
                forgetByButton();
            }
            fillRed = uint16_t(t * 65535 / kFillMs);
            return;
        }
        if (held) return;
        if (t >= kRingMs) {  // the first hold closed the ring: ask for the second
            held = true;
            holdRing = 0;
            confirmUntil = now + kConfirmMs;
        } else {
            holdRing = t < kHoldMs ? 0 : uint16_t((t - kHoldMs) * 65535 / (kRingMs - kHoldMs));
        }
    } else if (!pressed && down) {
        down = false;
        const uint16_t hold = holdRing;
        holdRing = 0;
        if (confirming) {  // let go before the clock filled: cancelled
            confirming = false;
            fillRed = 0;
            return;
        }
        if (held) {  // the ring closed: the window for the second hold runs from now
            confirmUntil = now + kConfirmMs;
            return;
        }
        if (hold) {  // "IP" or "AP", then "RST", which before the ring closes cancels
            pending = false;
            if (hold < kHoldIpUntil) {
                if (netOnline() && netWebHome()) showIp();
                else if (apOn()) showAp();
                else apOpen();  // pollNetwork() scrolls its address
            }
            return;
        }
        if (now - since < 40) return;  // bounce
        if (engineTextOn()) {  // a press while the address scrolls only stops it
            engineHideText();
            pending = false;
            return;
        }
        if (pending && now - releasedAt < kDoublePressMs) {
            pending = false;
            nextBackground();
        } else {
            pending = true;
            releasedAt = now;
        }
    }
    if (pending && !down && now - releasedAt >= kDoublePressMs) {
        pending = false;
        if (!stepScene()) nextBackground();
    }
}

// --- main ---------------------------------------------------------------------------------

void setup() {
    Serial.begin(115200);
    pinMode(kButtonPin, INPUT_PULLUP);
    delay(5);
    buttonIdle = digitalRead(kButtonPin);
    analogReadResolution(10);  // 0..1023, the scale the engine expects
    analogSetPinAttenuation(kLightPin, ADC_11db);  // up to about 3.1 V
    loadSettings();
    loadAnims();
    phonesBegin();
    setenv("TZ", cfg.tz, 1);
    tzset();
    engineBegin(uint32_t(ESP.getEfuseMac()) ^ esp_random());

    strip.Begin();
    strip.Show();

    sntp_set_time_sync_notification_cb(onNtp);
    netBegin();
    bleBegin(BleHandlers{bleRequest, bleGone, otaData});
}

void loop() {
    static uint32_t lightAt = 0, countedAt = 0;
    const uint32_t now = millis();

    pollNetwork();
    bleLoop(frameIfDue);
    otaLoop();
    pollPairing();
    pollEvents();
    bleAdvertise((timeValid() ? kAdvTimeValid : 0) | (phonesCount() ? kAdvPaired : 0) |
                 (netOnline() ? kAdvWifiOnline : 0));
    pollButton();
    pollPlaylist();
    pollWeather();

    if (now - lightAt >= 100) {
        lightAt = now;
        lightLevel += (analogRead(kLightPin) - lightLevel) * 0.05f;
    }
    if (now - countedAt >= 1000) {
        fps = frames * 1000 / (now - countedAt);
        frames = 0;
        countedAt = now;
    }
    if (saveAt && int32_t(now - saveAt) >= 0) {
        saveAt = 0;
        saveSettings();
    }
    frameIfDue();
    delay(1);  // let the CPU idle between frames instead of spinning
}
