// Digits, their styles and transitions, the colon, the seconds ring, the
// temperature, the hourly chime and the night mode.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

#include <initializer_list>

#include "engine.h"
#include "font.h"

static uint8_t cov[LED_COUNT], covA[LED_COUNT], covB[LED_COUNT];

struct Face {
    int8_t d[4];  // digits, -1 = blank
    bool operator==(const Face& o) const { return memcmp(d, o.d, sizeof(d)) == 0; }
};
static const int kSlotX[4] = {1, 5, 11, 15};

static Face timeFace(int h, int m, bool lead) {
    return Face{{int8_t(h >= 10 || lead ? h / 10 : -1), int8_t(h % 10), int8_t(m / 10), int8_t(m % 10)}};
}

static inline void put(uint8_t* c, int led, uint8_t v) {
    if (led >= 0) c[led] = qadd8(c[led], v);
}

// Glyph at diagonal cell (x0, y0) moved down by dy256 / 256 rows, clipped to rows lo..hi.
static void glyph(uint8_t* c, const uint8_t* cols, int w, int x0, int y0, int dy256, uint8_t level, int lo, int hi) {
    const int whole = dy256 >= 0 ? dy256 >> 8 : -((-dy256 + 255) >> 8);
    const int frac = dy256 - whole * 256;
    const uint8_t a = level * (256 - frac) >> 8, b = level * frac >> 8;
    for (int col = 0; col < w; col++)
        for (int r = 0; r < 5; r++) {
            if (!(cols[col] >> r & 1)) continue;
            const int y = y0 + r + whole;
            if (a && y >= lo && y <= hi) put(c, ledDiag(x0 + col, y), a);
            if (b && y + 1 >= lo && y + 1 <= hi) put(c, ledDiag(x0 + col, y + 1), b);
        }
}

static void drawDigits(uint8_t* c, const Face& f, uint8_t font, uint8_t level) {
    const FontInfo& fi = kFonts[font];
    for (int s = 0; s < 4; s++)
        if (f.d[s] >= 0) glyph(c, fi.glyph[f.d[s]], fi.width, kSlotX[s], 1, 0, level, 0, DIAG_H - 1);
}

// --- transitions ----------------------------------------------------------------

static Face shown{{-2, -2, -2, -2}}, from;
static uint32_t transAt = 0;
static uint8_t transKind = kTransNone, transSeed = 0;
static bool transOn = false;
static volatile bool transAgain = false;

void engineTransNow() { transAgain = true; }

static uint32_t transLength(uint8_t kind) {
    switch (kind) {
        case kTransFade: return 700;
        case kTransRoll: return 600;
        case kTransFall: return 1700;
        case kTransDissolve: return 900;
        default: return 0;
    }
}

// A ball that falls (or drops in) along a zigzag, f rows below its place.
static void fallingBall(uint8_t* c, int led, float f, uint8_t zig) {
    const int gx = gGx[led], row = gRow[led];
    const int whole = int(floorf(f));
    const uint8_t frac = uint8_t((f - whole) * 255);
    auto at = [&](int k, uint8_t v) {
        const int side = (zig & 1) ? 1 : -1;
        const int dx = (k & 1) ? side : 0;
        if (v) put(c, ledAt(gx + dx, row + k), v);
    };
    at(whole, 255 - frac);
    at(whole + 1, frac);
}

static void transitionCov(uint8_t font, uint32_t elapsed) {
    const uint32_t len = transLength(transKind);
    const uint16_t p = elapsed >= len ? 65535 : elapsed * 65535 / len;
    memset(cov, 0, sizeof(cov));
    switch (transKind) {
        case kTransFade:
        case kTransDissolve: {
            memset(covA, 0, sizeof(covA));
            memset(covB, 0, sizeof(covB));
            drawDigits(covA, from, font, 255);
            drawDigits(covB, shown, font, 255);
            for (int i = 0; i < LED_COUNT; i++) {
                if (transKind == kTransFade)
                    cov[i] = blend(Rgb{covA[i], 0, 0}, Rgb{covB[i], 0, 0}, ease16(p) >> 8).r;
                else
                    cov[i] = (p >> 8) > hash8(i, transSeed) ? covB[i] : covA[i];
            }
            break;
        }
        case kTransRoll: {
            const FontInfo& fi = kFonts[font];
            const int dy = (ease16(p) * 6 * 256) >> 16;
            for (int s = 0; s < 4; s++) {
                if (from.d[s] == shown.d[s]) {
                    if (shown.d[s] >= 0) glyph(cov, fi.glyph[shown.d[s]], fi.width, kSlotX[s], 1, 0, 255, 0, 6);
                    continue;
                }
                if (from.d[s] >= 0) glyph(cov, fi.glyph[from.d[s]], fi.width, kSlotX[s], 1, dy, 255, 1, 5);
                if (shown.d[s] >= 0) glyph(cov, fi.glyph[shown.d[s]], fi.width, kSlotX[s], 1, dy - 6 * 256, 255, 1, 5);
            }
            break;
        }
        case kTransFall: {
            memset(covA, 0, sizeof(covA));
            memset(covB, 0, sizeof(covB));
            drawDigits(covA, from, font, 255);
            drawDigits(covB, shown, font, 255);
            const float g = 7.0f / (600.0f * 600.0f);  // 7 rows in 0.6 s
            for (int i = 0; i < LED_COUNT; i++) {
                const bool a = covA[i] > 127, b = covB[i] > 127;
                if (a && b) {
                    put(cov, i, 255);
                } else if (a) {  // falls out
                    const int32_t t = int32_t(elapsed) - hash8(i, transSeed) * 400 / 255;
                    fallingBall(cov, i, t > 0 ? g * t * t : 0.0f, hash8(i, transSeed + 7));
                } else if (b) {  // drops in from above
                    const int32_t land = 800 + hash8(i, transSeed + 1) * 800 / 255;
                    const int32_t t = land - int32_t(elapsed);
                    fallingBall(cov, i, t > 0 ? -g * t * t : 0.0f, hash8(i, transSeed + 9));
                }
            }
            break;
        }
        default: drawDigits(cov, shown, font, 255); break;
    }
    if (elapsed >= len) transOn = false;
}

// --- helpers ------------------------------------------------------------------------

static uint8_t colonLevel(uint16_t ms) {  // AlexGyver's soft blink
    if (ms < 100) return ms * 255 / 100;
    if (ms < 500) return 255;
    if (ms < 600) return (600 - ms) * 255 / 100;
    return 0;
}

static Rgb tempColour(float t) {
    struct Key {
        float t;
        uint32_t c;
    };
    static const Key keys[] = {{-20, 0x2850ff}, {0, 0xb4dcff}, {15, 0xffdc3c}, {30, 0xff2800}};
    if (t <= keys[0].t) return rgb(keys[0].c);
    for (int k = 0; k < 3; k++)
        if (t < keys[k + 1].t)
            return blend(rgb(keys[k].c), rgb(keys[k + 1].c), uint8_t((t - keys[k].t) * 255 / (keys[k + 1].t - keys[k].t)));
    return rgb(keys[3].c);
}

static void tempCov(uint8_t* c, float temp, uint8_t font) {
    const FontInfo& fi = kFonts[font];
    const int v = int(lroundf(temp));
    const int a = v < 0 ? -v : v;
    const uint8_t* g[4];
    int w[4], n = 0;
    if (v < 0) g[n] = kGlyphMinus, w[n++] = 3;
    if (a >= 10) g[n] = fi.glyph[a / 10 % 10], w[n++] = fi.width;
    g[n] = fi.glyph[a % 10], w[n++] = fi.width;
    g[n] = kGlyphDegree, w[n++] = 3;
    int total = n - 1;
    for (int k = 0; k < n; k++) total += w[k];
    int x = 1 + (18 - total) / 2;
    for (int k = 0; k < n; k++) {
        glyph(c, g[k], w[k], x, 1, 0, 255, 0, DIAG_H - 1);
        x += w[k] + 1;
    }
}

// Brightness of a ball, 0..255, as it looks in the room: half the
// strongest channel (a pure red LED glows bright on a white ball) and half
// the weighted sum (green looks brightest, blue least).
static inline int lum(Rgb c) {
    return (max8(c.r, max8(c.g, c.b)) + ((5 * c.r + 8 * c.g + 3 * c.b) >> 4)) >> 1;
}

// The background gives way to the digits where it could be taken for them.
// A ball near the colour of the digit and nearly as bright merges with the
// digit on the clock: the balls touch and light bleeds between them. Such a
// ball is dimmed until it looks clearly darker than the digit. The eye
// takes in roughly the square root of the light, so "half as bright" needs
// a quarter of it. At the default strength a ball of the digit's colour may
// look about 0.37 as bright (a tenth of the light), one of another colour,
// which reads apart a little sooner, about half; `amount` 0..255 is the
// strength, 255 going down to 0.2 and 0.35.
Rgb engineGiveWay(Rgb back, Rgb ink, uint8_t amount) {
    const int mb = max8(back.r, max8(back.g, back.b)), mi = max8(ink.r, max8(ink.g, ink.b));
    if (!amount || mb < 4 || mi < 4) return back;
    // colour difference: the largest channel gap with both scaled to the same peak
    auto gap = [&](uint8_t b, uint8_t i) { return abs(int(b) * 255 / mb - int(i) * 255 / mi); };
    const int d = std::max(gap(back.r, ink.r), std::max(gap(back.g, ink.g), gap(back.b, ink.b)));
    const float same = d <= 40 ? 1.0f : d >= 150 ? 0.0f : float(150 - d) / 110.0f;
    // the brightness the eye may see in the ball against the digit
    const float allowed = 0.35f - 0.15f * same;  // at full strength
    const float target = 1.0f - (1.0f - allowed) * float(amount) / 255.0f;
    const float ratio = float(lum(back)) / float(lum(ink) > 0 ? lum(ink) : 1);  // linear light
    const float limit = powf(target, 2.2f);  // perceived -> linear
    if (ratio <= limit) return back;
    return scale(back, uint8_t(limit / ratio * 255.0f));
}

bool engineIsNight(const Settings& cfg, const FrameInput& in) {
    static bool dark = false;
    switch (cfg.nightSrc) {
        case kNightSchedule: {
            if (cfg.nightFrom == cfg.nightTo) return false;
            const int h = in.hour;
            if (cfg.nightFrom < cfg.nightTo) return h >= cfg.nightFrom && h < cfg.nightTo;
            return h >= cfg.nightFrom || h < cfg.nightTo;
        }
        case kNightLight: {
            const int thr = cfg.nightLight * 4;
            if (in.light < thr) dark = true;
            else if (in.light > thr + 24) dark = false;
            return dark;
        }
        default: return false;
    }
}

// --- chime ----------------------------------------------------------------------------

static uint32_t chimeAt = 0;
static uint8_t chimeKind = 0;
static bool chimeOn = false;
static constexpr uint32_t kChimeMs = 4000;

void engineChimeNow(uint32_t ms) {
    chimeAt = ms;
    chimeKind = 0;  // chosen on the next frame from the settings
    chimeOn = true;
}

// --- scrolling text -----------------------------------------------------------------

static constexpr int kTextColsPerSec = 7;
static constexpr int kTextPasses = 2;
static constexpr int kTextMaxCols = 128;  // the access point's address and password
static const Rgb kTextInk{255, 220, 180};
static uint8_t textCols[kTextMaxCols];  // glyph columns, bit 0 = top row
static int textW = 0;
static uint32_t textAt = 0;
static bool textOn = false;

// Glyph columns for one character; anything unknown is a 2-column gap.
static const uint8_t* charGlyph(char ch, int& w) {
    static const uint8_t dot[1] = {0x10};
    w = 3;
    switch (ch) {
        case '.': w = 1; return dot;
        case '-': return kGlyphMinus;
        case 'A': return kGlyphA;
        case 'B': return kGlyphB;
        case 'I': return kGlyphI;
        case 'P': return kGlyphP;
        case 'R': return kGlyphR;
        case 'S': return kGlyphS;
        case 'T': return kGlyphT;
        default:
            if (ch >= '0' && ch <= '9') return kFonts[kFontPlain].glyph[ch - '0'];
            w = 2;
            return nullptr;
    }
}

// Lays a string out as glyph columns with a blank column between glyphs.
static int layoutText(const char* text, uint8_t* cols, int maxCols) {
    int n = 0;
    for (const char* p = text; *p; p++) {
        int w;
        const uint8_t* g = charGlyph(*p, w);
        if (n + w + 1 > maxCols) break;
        for (int k = 0; k < w; k++) cols[n++] = g ? g[k] : 0;
        cols[n++] = 0;
    }
    return n ? n - 1 : 0;  // no gap after the last glyph
}

void engineShowText(const char* text, uint32_t ms) {
    textW = layoutText(text, textCols, kTextMaxCols);
    textAt = ms;
    textOn = textW > 0;
}

void engineDrawLabel(Rgb* fb, const char* text, Rgb colour) {
    uint8_t cols[DIAG_W];
    const int w = layoutText(text, cols, DIAG_W);
    const int x0 = 1 + (18 - w) / 2;  // the span the time uses
    memset(fb, 0, sizeof(Rgb) * LED_COUNT);
    for (int j = 0; j < w; j++)
        for (int r = 0; r < 5; r++) {
            const int i = cols[j] >> r & 1 ? ledDiag(x0 + j, 1 + r) : -1;
            if (i >= 0) fb[i] = colour;
        }
}

void engineHideText() { textOn = false; }
bool engineTextOn() { return textOn; }

void engineDrawHold(Rgb* fb, uint16_t progress, uint32_t ms, bool confirm, bool ap) {
    static const Rgb kIp{40, 140, 255}, kRst{255, 0, 0};
    const bool ip = !confirm && progress < kHoldIpUntil;
    const Rgb c = ip ? kIp : kRst;
    // waiting for the confirming tap: the label blinks, the ring stays lit
    engineDrawLabel(fb, ip ? (ap ? "AP" : "IP") : "RST", confirm && ms % 500 >= 300 ? scale(c, 40) : c);
    engineDrawRing(fb, progress, c);
}

void engineDrawRing(Rgb* fb, uint16_t progress, Rgb c) {
    if (!gRingLen) return;
    const uint32_t pos = uint32_t(gRingLen) * progress / 256;  // in 1/256 of a ball
    for (int k = 0; k <= int(pos >> 8) && k < gRingLen; k++)
        fb[gRing[k]] = k < int(pos >> 8) ? c : scale(c, pos & 255);  // the head fades in
}

void engineDrawUpdate(Rgb* fb, uint16_t progress) {
    static const Rgb kGreen{40, 255, 90};
    char pct[4];
    snprintf(pct, sizeof(pct), "%u", unsigned(uint32_t(progress) * 100 / 65535));
    engineDrawLabel(fb, pct, kGreen);
    engineDrawRing(fb, progress, kGreen);
}

void engineDrawFill(Rgb* fb, uint16_t progress) {
    static const Rgb kRst{255, 0, 0};
    memset(fb, 0, sizeof(Rgb) * LED_COUNT);
    const uint32_t pos = uint32_t(LED_COUNT) * progress / 256;  // in 1/256 of a ball
    for (int k = 0; k <= int(pos >> 8) && k < LED_COUNT; k++)
        fb[gSand[k]] = k < int(pos >> 8) ? kRst : scale(kRst, pos & 255);
}

// Text enters at the right edge and leaves at the left, one column per
// 1 / kTextColsPerSec s. It steps rather than glides: blended in-between
// frames turn 3x5 digits on balls into a blur.
static bool drawText(uint32_t ms, Rgb* fb) {
    const int32_t pass = DIAG_W + textW;
    const int32_t p = int32_t(uint64_t(ms - textAt) * kTextColsPerSec / 1000);
    if (p >= pass * kTextPasses) {
        textOn = false;
        return false;
    }
    const int x0 = DIAG_W - p % pass;  // left edge of the text
    memset(fb, 0, sizeof(Rgb) * LED_COUNT);
    for (int j = 0; j < textW; j++)
        for (int r = 0; r < 5; r++) {
            const int i = textCols[j] >> r & 1 ? ledDiag(x0 + j, 1 + r) : -1;
            if (i >= 0) fb[i] = kTextInk;
        }
    return true;
}

// --- main -------------------------------------------------------------------------------

void engineBegin(uint32_t seed) {
    seedRandom(seed);
    gridBegin();
}

// The light sensor reads roughly the logarithm of the room light, and the
// eye sees LED brightness roughly as its square root, so the brightness
// follows the square of the reading: dim rooms get a dim clock.
static uint8_t dayBright(const Settings& cfg, const FrameInput& in) {
    if (cfg.autoBright) {
        const uint32_t k = in.light > 1023 ? 1023 : in.light;
        return cfg.brightMin + (int(cfg.brightMax) - cfg.brightMin) * int(k * k / 1023) / 1023;
    }
    return cfg.bright;
}

// --- boot intro --------------------------------------------------------------------

static constexpr uint32_t kIntroMs = 1700;
static constexpr uint32_t kIntroLatest = 3000;  // starts only this soon after power-on

// A rainbow ring opens from the middle to the edge, leaving a fading glow:
// every ball lights once, which also shows a dead LED at a glance.
void engineDrawIntro(Rgb* fb, uint32_t t) {
    static constexpr int cx = 19 * (kPitch / 2), cy = 3 * kRowPitch;
    const int r = int(uint32_t(ease16(t >= 1300 ? 65535 : t * 65535 / 1300)) * 2900 >> 16);
    const uint8_t fade = t < 1300 ? 255 : t >= kIntroMs ? 0 : 255 - (t - 1300) * 255 / (kIntroMs - 1300);
    for (int i = 0; i < LED_COUNT; i++) {
        const int dx = gPx[i] - cx, dy = gPy[i] - cy;
        const int d = int(isqrt32(uint32_t(dx * dx) + uint32_t(dy * dy)));
        uint8_t v = 0;
        if (d <= r) v = r - d < 1100 ? 255 - (r - d) * 200 / 1100 : 55;
        else if (d < r + 160) v = (r + 160 - d) * 255 / 160;
        const float a = atan2f(float(dy) * 3, float(dx));  // the clock is wide: spread the hues
        const uint8_t hue = uint8_t(int(a * (128.0f / 3.14159265f)) + t / 6);
        fb[i] = hsv8(hue, 220, scale8(v, fade));
    }
}

// --- the clock face ----------------------------------------------------------------

enum Mode : uint8_t { kModeIntro, kModeSetup, kModeWaiting, kModeClock, kModeText };

static uint8_t drawFace(const Settings& cfg, const FrameInput& in, Rgb* fb, uint8_t& mode, Look& look,
                        bool& chime) {
    static uint32_t introAt = 0;
    static bool introDone = false;
    if (!introDone) {
        if (!introAt) introAt = in.ms ? in.ms : 1;
        if (introAt <= kIntroLatest && in.ms - introAt < kIntroMs) {
            mode = kModeIntro;
            engineDrawIntro(fb, in.ms - introAt);
            return 120;
        }
        introDone = true;
    }

    if (textOn && drawText(in.ms, fb)) {
        mode = kModeText;
        return max8(dayBright(cfg, in), 60);  // readable at night too
    }

    if (!in.timeValid) {  // no Wi-Fi: blue dashes, open the app; no time yet: white dashes
        mode = in.noNetwork ? kModeSetup : kModeWaiting;
        memset(fb, 0, sizeof(Rgb) * LED_COUNT);
        const uint8_t v = 90 + scale8(sin16(in.ms * 30) / 256 + 128, 128);
        const Rgb c = in.noNetwork ? hsv8(160, 255, v) : rgb(v, v, v);
        for (int x : {1, 5, 11, 15})
            for (int k = 0; k < 3; k++) {
                const int i = ledDiag(x + k, 3);
                if (i >= 0) fb[i] = c;
            }
        return 120;
    }

    mode = kModeClock;
    const bool night = engineIsNight(cfg, in);
    look = cfg.look;
    if (night) {
        look.back = kBackNone;
        look.style = kStyleSolid;
        look.r = cfg.nr;
        look.g = cfg.ng;
        look.b = cfg.nb;
    }
    const uint8_t font = look.font < kFontCount ? look.font : 0;
    const Ctx ctx{look, in, cfg, uint32_t(uint64_t(in.ms) * look.speed / 64)};
    const Rgb ink = rgb(look.r, look.g, look.b);

    // hourly chime
    static int chimeHour = -1;
    if (cfg.chime != kChimeOff && !night && in.minute == 0 && in.second == 0 && chimeHour != in.hour) {
        chimeHour = in.hour;
        engineChimeNow(in.ms);
    }
    if (chimeOn && (in.ms - chimeAt >= kChimeMs || night)) chimeOn = false;
    if (chimeOn && !chimeKind) {
        const uint8_t k = cfg.chime == kChimeOff || cfg.chime == kChimeRandom ? kChimeRandom : cfg.chime;
        chimeKind = k == kChimeRandom ? kChimeWave + rand32() % 2 : k;
    }
    chime = chimeOn;

    // background
    if (chimeOn) drawChime(chimeKind, in.ms - chimeAt, fb);
    else drawBackground(look.back, ctx, fb);

    // an animation without the time: the background alone
    const Face now = timeFace(in.hour, in.minute, cfg.leadZero);
    if (look.style == kStyleHidden) {
        shown = now;  // no minute change waiting when the time comes back
        transOn = false;
        return dayBright(cfg, in);
    }

    // seconds dot around the edge, with a short tail
    if (cfg.ring && !night && !chimeOn && gRingLen) {
        const uint32_t pos = (uint32_t(in.second) * 1000 + in.milli) * gRingLen * 256 / 60000;
        const int head = pos >> 8, frac = pos & 255;
        for (int k = 0; k < 4; k++) {  // the tail fades over 4 balls
            const int behind = frac + k * 256;
            const int i = gRing[(head - k + gRingLen) % gRingLen];
            fb[i] = blend(fb[i], ink, 255 - behind * 255 / 1024);
        }
        const int next = gRing[(head + 1) % gRingLen];
        fb[next] = blend(fb[next], ink, frac);
    }

    // digits
    if (shown.d[0] == -2) {
        shown = now;
    } else if (!(now == shown) || transAgain) {
        // asked to show it again: change from the minute before, as it was a moment ago
        const bool again = now == shown;
        transAgain = false;
        from = again ? timeFace(in.minute ? in.hour : (in.hour + 23) % 24, (in.minute + 59) % 60, cfg.leadZero) : shown;
        shown = now;
        transAt = in.ms;
        transKind = look.trans == kTransRandom ? kTransFade + rand32() % 4 : look.trans;
        transSeed = rand8();
        transOn = transKind != kTransNone;
    }
    if (transOn) {
        transitionCov(font, in.ms - transAt);
    } else {
        memset(cov, 0, sizeof(cov));
        drawDigits(cov, shown, font, 255);
    }

    // temperature instead of the time for a few seconds
    uint8_t tw = 0;
    if (cfg.tempEvery && in.weather.valid && !night && in.minute % cfg.tempEvery == 0 && in.second >= 30 &&
        in.second < 36) {
        const uint32_t e = (in.second - 30) * 1000 + in.milli;
        tw = e < 300 ? e * 255 / 300 : e > 5700 ? (6000 - e) * 255 / 300 : 255;
        memset(covA, 0, sizeof(covA));
        tempCov(covA, in.weather.temp, font);
        for (int i = 0; i < LED_COUNT; i++) cov[i] = blend(Rgb{cov[i], 0, 0}, Rgb{covA[i], 0, 0}, tw).r;
    }

    // colon
    const uint8_t cl = scale8(cfg.colonBlink ? colonLevel(in.milli) : 255, 255 - tw);
    put(cov, ledDiag(9, 2), cl);
    put(cov, ledDiag(kFonts[font].colonX2, 4), cl);

    // colour the digits over the background
    const Rgb tcol = tw ? tempColour(in.weather.temp) : Rgb{0, 0, 0};
    const Rgb field = look.back == kBackNone && !chimeOn ? scale(ink, 110) : Rgb{0, 0, 0};
    for (int i = 0; i < LED_COUNT; i++) {
        Rgb col = ink;
        if (look.style == kStylePalette) col = palette(look.pal, uint16_t(gPx[i] * 13 + ctx.count * 2 + 32768));
        else if (look.style == kStyleRainbow) col = hsv8(uint8_t(gPx[i] / 20 + in.ms / 100), 255, 255);
        if (tw) col = blend(col, tcol, tw);

        if (look.style == kStyleInverse) {
            const Rgb base = look.back == kBackNone && !chimeOn ? field : fb[i];
            fb[i] = blend(base, Rgb{0, 0, 0}, cov[i]);
            continue;
        }
        uint8_t halo = cov[i];
        for (int d = 0; d < 6; d++)
            if (gNb[i][d] != kNone) halo = max8(halo, cov[gNb[i][d]]);
        // next to a digit in full, further off by half
        const Rgb back = engineGiveWay(fb[i], col, scale8(cfg.contrast, 128 + halo / 2));
        if (look.style == kStyleGlow) fb[i] = blend(back, col, max8(cov[i], scale8(halo, 50)));
        else fb[i] = blend(back, col, cov[i]);
    }

    if (night) return cfg.nightBright;
    return dayBright(cfg, in);
}

// --- crossfades, brightness and the index dots ---------------------------------------

static constexpr uint32_t kFadeMs = 600;
static Rgb lastOut[LED_COUNT], fadeFrom[LED_COUNT];

// What decides that the picture changes as a whole: then the last frame
// blends into the new one instead of jumping.
struct FadeKey {
    uint8_t mode;
    bool chime;
    Look look;
    bool operator!=(const FadeKey& o) const {
        return mode != o.mode || chime != o.chime || memcmp(&look, &o.look, sizeof(Look)) != 0;
    }
};

static uint32_t indexAt = 0;
static uint8_t indexPos = 0, indexCount = 0;
static constexpr uint32_t kIndexMs = 1800;

void engineShowIndex(uint8_t index, uint8_t count, uint32_t ms) {
    indexPos = index;
    indexCount = count;
    indexAt = ms ? ms : 1;
}

// One dot per scene (or background) along the bottom row, the current one
// bright; it fades out after a moment.
static void drawIndex(Rgb* fb, uint32_t ms) {
    if (!indexAt) return;
    const uint32_t age = ms - indexAt;
    if (age >= kIndexMs || !indexCount) {
        indexAt = 0;
        return;
    }
    const uint8_t a = age < 150 ? age * 255 / 150 : age > kIndexMs - 400 ? (kIndexMs - age) * 255 / 400 : 255;
    int row[XY_W], n = 0;
    for (int gx = 0; gx < XY_W; gx++) {
        const int i = ledAt(gx, XY_H - 1);
        if (i >= 0) row[n++] = i;
    }
    static const Rgb kOn{255, 220, 180}, kOff{40, 34, 28};
    if (indexCount > n) {  // more than the row holds: a bar up to the current one
        const int pos = indexPos * (n - 1) / (indexCount - 1);
        for (int k = 0; k < n; k++) fb[row[k]] = blend(fb[row[k]], k == pos ? kOn : k < pos ? kOff : Rgb{0, 0, 0}, a);
        return;
    }
    const int first = (n - indexCount) / 2;
    for (int k = 0; k < n; k++) {
        const int slot = k - first;
        const Rgb c = slot < 0 || slot >= indexCount ? Rgb{0, 0, 0} : slot == indexPos ? kOn : kOff;
        fb[row[k]] = blend(fb[row[k]], c, a);
    }
}

// Brightness glides on a log scale, so day to night and a moved slider
// change smoothly rather than in a step.
static uint8_t glide(uint8_t target, uint32_t ms) {
    static float level = -1;
    static uint32_t at = 0;
    const float goal = logf(float(target ? target : 1));
    if (level < 0) level = goal;
    const float k = 1.0f - expf(-float(ms - at) / 250.0f);
    at = ms;
    level += (goal - level) * (k > 0 && k <= 1 ? k : 1);
    const float v = expf(level);
    return v >= 254.5f ? 255 : uint8_t(v + 0.5f);
}

uint8_t engineRender(const Settings& cfg, const FrameInput& in, Rgb* fb) {
    static FadeKey prev{};
    static bool havePrev = false, fading = false;
    static uint32_t fadeAt = 0;

    FadeKey key{};
    const uint8_t target = drawFace(cfg, in, fb, key.mode, key.look, key.chime);
    if (havePrev && key != prev) {
        memcpy(fadeFrom, lastOut, sizeof(lastOut));
        fadeAt = in.ms;
        fading = true;
    }
    prev = key;
    havePrev = true;
    if (fading) {
        const uint32_t e = in.ms - fadeAt;
        if (e >= kFadeMs) {
            fading = false;
        } else {
            const uint8_t p = ease16(e * 65535 / kFadeMs) >> 8;
            for (int i = 0; i < LED_COUNT; i++) fb[i] = blend(fadeFrom[i], fb[i], p);
        }
    }
    memcpy(lastOut, fb, sizeof(lastOut));
    drawIndex(fb, in.ms);
    return glide(target, in.ms);
}
