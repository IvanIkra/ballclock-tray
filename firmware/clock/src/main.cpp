// BallClock: 128 table tennis balls on a WS2812B strip, ESP32-S3 SuperMini.
//
// - Wi-Fi setup: on first start (or after a long button press) the clock
//   opens the "BallClock-Setup" access point with a captive portal.
// - Time from NTP, time zone in settings (Moscow by default).
// - Settings page at http://ballclock.local/, with the firmware update
//   (POST /update; the clock shows the progress as a green ring).
// - Button on GPIO8: short press = next scene (or next background when no
//   scene is saved), double press = next background; dots on the bottom row
//   say which one it is. A hold of 2 s darkens
//   the clock and fills a ring round the edge: letting go while it says "IP"
//   (blue, up to 3.5 s) scrolls the clock's IP address; then it says "RST"
//   in red. Once the ring closes (4.5 s) "RST" blinks for 5 s: a second hold
//   started in that time fills the clock red over 3 s and forgets Wi-Fi.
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
#include <WiFiManager.h>
#include <esp_system.h>
#include <sys/time.h>
#include <time.h>

#include "engine.h"
#include "font.h"
#include "page_gz.h"
#include "palettes.h"
#include "rpc.h"
#include "settings.h"

static constexpr uint8_t kStripPin = 4;   // to the 74AHCT125, then DIN
static constexpr uint8_t kButtonPin = 8;  // TTP223 OUT, either polarity
static constexpr uint8_t kLightPin = 9;   // ADC1: LDR to 3.3 V, 10k to GND
static constexpr char kHostname[] = "ballclock";
static constexpr char kApName[] = "BallClock-Setup";
static constexpr char kVersion[] = "1.10";  // shown on the settings page
static constexpr uint32_t kHoldMs = 2000;     // a hold, not a press: the ring starts
static constexpr uint32_t kRingMs = 4500;     // the ring closes: ask for the tap
static constexpr uint32_t kConfirmMs = 5000;  // time to start the confirming hold
static constexpr uint32_t kFillMs = 3000;     // the confirming hold
static constexpr uint32_t kDoublePressMs = 350;
static constexpr uint16_t kMaPerChannel = 17;  // WS2812B at full, per colour
static constexpr uint16_t kMaIdle = 1;         // per LED, dark
static constexpr uint32_t kWeatherEveryMs = 15UL * 60 * 1000;
static constexpr uint32_t kWeatherRetryMs = 60UL * 1000;
static constexpr uint32_t kWifiRetryMs = 15000;
static constexpr uint32_t kWeatherStaleMs = 3UL * 60 * 60 * 1000;

// One lane of the 8-lane LCD output; NeoEsp32Rmt0Ws2812xMethod is the old RMT way.
NeoPixelBus<NeoGrbFeature, NeoEsp32LcdX8Ws2812xMethod> strip(LED_COUNT, kStripPin);
WebServer server(80);
WiFiManager wm;

Settings cfg;
Rgb fb[LED_COUNT];
bool online = false;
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
uint32_t wifiRetries = 0;  // since boot, shown on /api/state
uint32_t playlistAt = 0;
bool portalSeen = false;  // Wi-Fi was set up since boot: show the new address

static Weather currentWeather(uint32_t& at);

// Additions to the WiFiManager setup portal (see setup()). The library's
// pages stay as they are; this style and script give them the settings
// page's look and plain words: a heading and a hint over the network list,
// the networks as rows, one main button, and the status messages rewritten
// (or dropped, as "No AP set" is).
static const char kPortalHead[] PROGMEM = R"HEAD(<meta name="theme-color" content="#16130f"><style>
body{background:#16130f;color:#f3ede4;font-family:system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;margin:0;padding:12px}
.wrap{width:100%;max-width:26rem;min-width:0}
h1{font-size:1.6rem;margin:.6rem 0 0;letter-spacing:.02em}h3{font-weight:400;color:#f3ede4a6;margin:.2rem 0 1rem}
body a,body a:hover{color:#f0a848;text-decoration:none}
body button,body input[type=submit]{background:#f0a848;color:#1b1408;font-weight:600;border-radius:12px;line-height:2.8rem;font-size:1.05rem}
body button.alt{background:none;color:#f3ede4;border:1px solid #ffffff2a;font-weight:500;line-height:2.4rem;font-size:.95rem}
body input,body select{background:#211d18;color:#f3ede4;border:1px solid #ffffff2a;border-radius:10px;padding:.7rem}
body input[type=checkbox]{width:auto;accent-color:#f0a848;vertical-align:middle}
label{color:#f3ede4b3;font-size:.9rem}hr{display:none}
body .msg{background:#211d18;border:1px solid #ffffff1a;border-left:5px solid #f0a848;border-radius:10px;line-height:1.45;padding:14px 16px}
body .msg.D{border-left-color:#e5604f}body .msg.S{border-left-color:#5bc27a}
.q{filter:invert(.9);float:none}.intro{color:#f3ede4cc;line-height:1.45;margin:0 0 1rem}
.net{display:flex;align-items:center;gap:.4rem;background:#211d18;border:1px solid #ffffff1a;border-radius:10px;padding:.7rem .8rem;margin:.4rem 0;cursor:pointer}
.net a{flex:1;color:#f3ede4;font-weight:600}.net.on{border-color:#f0a848;box-shadow:0 0 0 1px #f0a848}
</style><script>
addEventListener('DOMContentLoaded',()=>{
  document.title='BallClock';
  const w=document.querySelector('.wrap'),$=s=>document.querySelector(s),path=location.pathname;
  const why={'Authentication failure':'the password did not fit','AP not found':'the network is out of reach','Could not connect':'the network did not answer'};
  for(const m of document.querySelectorAll('.msg')){
    const t=m.textContent;
    if(t=='No AP set')m.remove();
    else if(t.startsWith('Saving')){m.insertAdjacentHTML('beforebegin','<h1>Saved</h1><h3>BallClock</h3>');m.innerHTML='The clock is joining your Wi-Fi: white dashes, then the time in about a minute.<br><br>This setup network then goes away. Switch this phone back to your home Wi-Fi; the settings page is <b>ballclock.local</b>.<br><br>If the clock shows blue dashes again, it could not join: connect to BallClock-Setup again and this page says why.'}
    else if(t.startsWith('Not connected')){
      const name=(m.childNodes[1]||{}).textContent||'',r=Object.keys(why).find(k=>t.includes(k));
      m.innerHTML=r?'Could not join <b></b>: '+why[r]+'. Tap Choose your Wi-Fi and check the password.':'Not joined <b></b> yet.';
      m.querySelector('b').textContent=name.replace(/^ to /,'');
      const h=$('h3');if(h)h.after(m);
    }
  }
  if(path=='/'){const h=$('h3');if(h)h.textContent='Wi-Fi setup';const b=$('form[action="/wifi"] button');if(b)b.textContent='Choose your Wi-Fi'}
  if(path=='/wifi'){
    w.insertAdjacentHTML('afterbegin','<h1>Your Wi-Fi</h1><p class="intro">Tap your network, type its password and Save. Only 2.4 GHz networks are listed: the clock cannot use 5 GHz.</p>');
    for(const a of document.querySelectorAll('a[data-ssid]')){const d=a.parentElement;d.className='net';
      d.onclick=e=>{if(e.target!==a)a.click();for(const x of document.querySelectorAll('.net'))x.classList.toggle('on',x===d)}}
    const L=(f,t)=>{const l=$('label[for='+f+']');if(l)l.textContent=t};L('s','Network');L('p','Password');L('showpass','Show password');
    for(const[f,t]of[['form[action*="refresh"] button','Scan again'],['form[action="/"] button','Back']]){const b=$(f);if(b){b.textContent=t;b.className='alt'}}
  }
});
</script>)HEAD";
static const char kPortalIntro[] PROGMEM =
    "<p class='intro'>Pick your home Wi-Fi and enter its password. The clock then joins it and shows the time "
    "in about a minute; its settings page is <b>ballclock.local</b> on that Wi-Fi.</p>";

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

static void renderFrame() {
    if (drawService(millis())) return;
    FrameInput in{};
    in.ms = millis();
    in.timeValid = timeValid();
    in.setupPortal = wm.getConfigPortalActive();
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
    const uint8_t bright = engineRender(cfg, in, fb);
    if (fillRed) {
        engineDrawFill(fb, fillRed);
    } else if (confirmUntil) {
        const int32_t left = int32_t(confirmUntil - in.ms);
        engineDrawHold(fb, left > 0 ? uint16_t(uint64_t(left) * 65535 / kConfirmMs) : 0, in.ms, true);
    } else if (holdRing) {
        engineDrawHold(fb, holdRing, in.ms);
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
    if (!cfg.weatherOn || !online || WiFi.status() != WL_CONNECTED || weatherBusy) return;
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
        applyNextScene(true);  // not saved: the flash would wear out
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
    j.reserve(1800);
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
    j += wifiRetries;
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
    if (r.has("tz")) {
        String tz = r.arg("tz").c_str();
        tz.trim();
        // goes into the JSON state as is, so no quotes or backslashes
        if (tz.length() && tz.length() < sizeof(cfg.tz) && tz.indexOf('"') < 0 && tz.indexOf('\\') < 0) {
            strlcpy(cfg.tz, tz.c_str(), sizeof(cfg.tz));
            setenv("TZ", cfg.tz, 1);
            tzset();
        }
    }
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

// wifi=1 also forgets the network; the clock restarts either way, so every
// setting takes effect from a clean start
static rpc::Reply handleReset(const rpc::Request& r) {
    static bool wifi = false;
    wifi = r.arg("wifi") == "1";
    defaultSettings(cfg);
    memset(sceneNames, 0, sizeof(sceneNames));
    namesDirty = true;
    saveSettings();
    rpc::Reply reply;
    reply.after = [] {
        delay(300);  // let the reply go out
        if (wifi) wm.resetSettings();
        ESP.restart();
    };
    return reply;
}

// --- routes ----------------------------------------------------------------------------

struct Route {
    const char* path;
    const char* method;  // nullptr: any
    rpc::Reply (*handle)(const rpc::Request&);
};
static const Route kRoutes[] = {
    {"/api/meta", nullptr, handleMeta},
    {"/api/state", nullptr, handleState},
    {"/api/service", nullptr, handleService},
    {"/api/set", "POST", handleSet},
    {"/api/scene", "POST", handleScene},
    {"/api/anims", nullptr, handleAnims},
    {"/api/mix", "POST", handleMix},
    {"/api/paint", "POST", handlePaint},
    {"/api/pal", "POST", handlePal},
    {"/api/chime", "POST", handleChime},
    {"/api/trans", "POST", handleTrans},
    {"/api/reset", "POST", handleReset},
};

static void serveHttp(const Route& route) {
    rpc::Request r;
    r.method = server.method() == HTTP_POST ? "POST" : "GET";
    r.path = route.path;
    for (int i = 0; i < server.args(); i++) r.params.emplace_back(server.argName(i).c_str(), server.arg(i).c_str());
    const rpc::Reply reply = route.handle(r);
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
    if (up.status == UPLOAD_FILE_START) {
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
    if (WiFi.status() == WL_CONNECTED) ip = WiFi.localIP().toString();
    else if (wm.getConfigPortalActive()) ip = WiFi.softAPIP().toString();
    engineShowText(ip.c_str(), millis());
}

static void startOnline() {
    online = true;
    if (portalSeen) showIp();
    WiFi.setTxPower(WIFI_POWER_15dBm);  // the portal may have reset it
    configTzTime(cfg.tz, "pool.ntp.org", "time.google.com");
    MDNS.begin(kHostname);
    MDNS.addService("http", "tcp", 80);
    server.on("/", [] {
        // never kept by the browser: after an update the page must match the firmware
        server.sendHeader("Cache-Control", "no-store");
        server.sendHeader("Content-Encoding", "gzip");
        sendSlowly(200, "text/html", kPageGz, sizeof(kPageGz));
    });
    for (const Route& route : kRoutes) {
        const Route* p = &route;
        const HTTPMethod method = route.method ? HTTP_POST : HTTP_ANY;
        server.on(route.path, method, [p] { serveHttp(*p); });
    }
    // the update form is on the settings page; old links to /update land there
    server.on("/update", HTTP_GET, [] {
        server.sendHeader("Location", "/#update");
        server.send(302);
    });
    server.on("/update", HTTP_POST, handleUpdateDone, handleUpload);
    server.begin();
    Serial.printf("online: http://%s.local/ (%s)\n", kHostname, WiFi.localIP().toString().c_str());
}

// --- Wi-Fi events -------------------------------------------------------------------

// Reconnects on its own after any drop: in tests the core did not recover
// from every disconnect, and WiFiManager does not retry once it has returned.
static void pollWifi() {
    static uint32_t lostAt = 0, retryAt = 0;
    const uint32_t now = millis();
    if (wm.getConfigPortalActive() || WiFi.status() == WL_CONNECTED) {
        lostAt = 0;
        return;
    }
    if (!lostAt) lostAt = retryAt = now;
    if (now - lostAt >= kWifiRetryMs && now - retryAt >= kWifiRetryMs) {
        retryAt = now;
        wifiRetries++;
        Serial.printf("wifi: retry %u\n", wifiRetries);
        WiFi.disconnect();
        WiFi.begin();  // the saved network
    }
}

static void logWifi(WiFiEvent_t event, WiFiEventInfo_t info) {
    if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED)
        Serial.printf("wifi: disconnected, reason %d\n", info.wifi_sta_disconnected.reason);
    else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP)
        Serial.printf("wifi: got %s, rssi %d\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
    else if (event == ARDUINO_EVENT_WIFI_STA_LOST_IP)
        Serial.println("wifi: lost IP");
}

// --- button ---------------------------------------------------------------------------

static void nextBackground() {
    cfg.look.back = (cfg.look.back + 1) % kBackCount;
    engineShowIndex(cfg.look.back, kBackCount, millis());
    saveLater();
}

// Next saved scene, with dots on the bottom row saying which of them it is.
static bool stepScene() {
    if (!applyNextScene()) return false;
    const uint16_t below = cfg.sceneMask & ((1 << playlistScene) - 1);
    engineShowIndex(__builtin_popcount(below), __builtin_popcount(cfg.sceneMask), millis());
    saveLater();
    return true;
}

// Level read at boot: a TTP223 idles LOW unless its pad A is bridged, a
// plain button to GND idles HIGH on the pull-up; the other level is a press.
static int buttonIdle = HIGH;

static void forgetWifi() {
    flashButton = 40;
    for (int i = 0; i < 40; i++) show(255), delay(20);
    wm.resetSettings();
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
                forgetWifi();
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
        if (hold) {  // "IP" shows the address, "RST" before the ring closed cancels
            pending = false;
            if (hold < kHoldIpUntil) showIp();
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
    setenv("TZ", cfg.tz, 1);
    tzset();
    engineBegin(uint32_t(ESP.getEfuseMac()) ^ esp_random());

    strip.Begin();
    strip.Show();

    WiFi.onEvent(logWifi);
    WiFi.setHostname(kHostname);  // before the mode, or the ESP32 ignores it
    WiFi.mode(WIFI_STA);
    // Full power (20 dBm) is not needed indoors and heats the small board
    // in its closed box; 15 dBm still covers a flat.
    WiFi.setTxPower(WIFI_POWER_15dBm);
    wm.setConfigPortalBlocking(false);
    wm.setConfigPortalTimeout(0);
    wm.setTitle("BallClock");
    // The setup portal shows only the network choice, in the settings
    // page's colours: no info, erase or firmware upload for anyone nearby.
    // Networks show signal bars and a lock (the library's default).
    static const char* kPortalMenu[] = {"custom", "wifi"};
    wm.setMenu(kPortalMenu, 2);
    wm.setCustomMenuHTML(kPortalIntro);
    wm.setCustomHeadElement(kPortalHead);
    wm.setShowInfoUpdate(false);
    wm.setShowInfoErase(false);
    // With a saved network the clock never falls back to setup mode on its
    // own: after a power cut it may boot before the router, so it keeps
    // retrying (pollWifi). Setup mode needs no saved network or a long press.
    // The connection is not waited for here (WiFiManager would block for up
    // to a minute with a dark strip): loop() goes online once it is up.
    if (wm.getWiFiIsSaved()) {
        WiFi.setAutoReconnect(true);
        WiFi.begin();
    } else {
        wm.autoConnect(kApName);  // no saved network: opens the setup portal at once
    }
}

void loop() {
    static uint32_t lightAt = 0;
    const uint32_t now = millis();

    wm.process();
    if (wm.getConfigPortalActive()) portalSeen = true;
    pollWifi();
    if (!online && WiFi.status() == WL_CONNECTED && !wm.getConfigPortalActive()) startOnline();
    if (online) server.handleClient();
    pollButton();
    pollPlaylist();
    pollWeather();

    if (now - lightAt >= 100) {
        lightAt = now;
        lightLevel += (analogRead(kLightPin) - lightLevel) * 0.05f;
    }
    if (saveAt && int32_t(now - saveAt) >= 0) {
        saveAt = 0;
        saveSettings();
    }
    frameIfDue();
    delay(1);  // let the CPU idle between frames instead of spinning
}
