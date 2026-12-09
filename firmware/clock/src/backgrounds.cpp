// Background effects. Gradient and Noise follow AlexGyver/BallClock (MIT);
// the rest are written for the hexagonal ball grid.
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <initializer_list>

#include "engine.h"

static constexpr int kFieldW = 38 * kPitch / 2;   // field width in position units
static constexpr int kFieldH = 6 * kRowPitch;     // field height

static uint32_t dist(int dx, int dy) { return isqrt32(uint32_t(dx * dx) + uint32_t(dy * dy)); }

// --- AlexGyver: gradient and Perlin noise --------------------------------------

static void gradient(Rgb* fb, uint8_t pal, uint8_t bright, uint8_t scl, uint8_t angle, uint32_t count) {
    const float a = angle * (6.2831853f / 256.0f);
    const float ca = cosf(a), sa = sinf(a);
    const float corners[4] = {0.0f, kFieldW * ca, -kFieldH * sa, kFieldW * ca - kFieldH * sa};
    float lo = corners[0], hi = corners[0];
    for (float v : corners) {
        if (v < lo) lo = v;
        if (v > hi) hi = v;
    }
    const float span = hi - lo > 1.0f ? hi - lo : 1.0f;
    for (int i = 0; i < LED_COUNT; i++) {
        const float f = (gPx[i] * ca - gPy[i] * sa - lo) / span;
        fb[i] = palette(pal, uint16_t(uint32_t(f * 1023.0f * scl) + count * 2), bright);
    }
}

static void noise(Rgb* fb, uint8_t pal, uint8_t bright, uint8_t scl, uint32_t count) {
    for (int i = 0; i < LED_COUNT; i++) {
        const uint32_t x = uint32_t(gPx[i]) * scl / 2;
        const uint32_t y = uint32_t(gPy[i]) * scl * 128 / kRowPitch;
        fb[i] = palette(pal, noise16(x + 0x100000, y + 0x100000, count * 32), bright);
    }
}

// --- fire ----------------------------------------------------------------------------

static uint8_t heat[LED_COUNT];

static void fire(Rgb* fb, const Ctx& c) {
    static uint32_t stepAt = 0;
    const uint32_t interval = 90 - c.look.speed * 7 / 10;
    if (c.in.ms - stepAt >= interval) {
        stepAt = c.in.ms;
        const int cooling = 20 + c.look.scale * 8 / 10;
        for (int i = 0; i < LED_COUNT; i++) heat[i] = qsub8(heat[i], randRange(0, cooling + 2));
        // rows top-down, so each row reads the rows below before they change
        for (int row = 0; row < XY_H - 1; row++)
            for (int gx = 0; gx < XY_W; gx++) {
                const int i = ledAt(gx, row);
                if (i < 0) continue;
                int sum = 0, n = 0;
                for (int d : {kSW, kSE})
                    if (gNb[i][d] != kNone) sum += heat[gNb[i][d]], n++;
                const int b2 = ledAt(gx, row + 2);
                if (b2 >= 0) sum += 2 * heat[b2], n += 2;
                if (n) heat[i] = sum / n;
            }
        for (int gx = 0; gx < XY_W; gx++) {
            const int i = ledAt(gx, XY_H - 1);
            if (i >= 0 && rand8() < 60) heat[i] = qadd8(heat[i], randRange(140, 255));
        }
    }
    for (int i = 0; i < LED_COUNT; i++) fb[i] = palette(c.look.pal, heat[i] * 240, c.look.backBright);
}

// --- plasma ----------------------------------------------------------------------------

static void plasma(Rgb* fb, const Ctx& c) {
    const uint32_t k = 2 + c.look.scale / 5;
    const uint32_t t = c.count;
    const int cx = kFieldW / 2 + sin16(t * 3) * (kFieldW / 2) / 32768;
    const int cy = kFieldH / 2 + sin16(t * 5 + 10000) * kFieldH / 32768;
    for (int i = 0; i < LED_COUNT; i++) {
        const int px = gPx[i], py = gPy[i];
        int32_t v = sin16(px * k + t * 8);
        v += sin16(py * k * 2 + t * 5);
        v += sin16((px + py) * k / 2 - t * 6);
        v += sin16(dist(px - cx, py - cy) * k + t * 7);
        fb[i] = palette(c.look.pal, uint16_t(v / 6 + int32_t(t)), c.look.backBright);
    }
}

// --- ripples and fireworks -----------------------------------------------------------

struct Ring {
    uint32_t start;
    uint16_t life;  // ms
    int16_t x, y;
    uint16_t col;   // palette index
    bool on;
};

static void drawRings(Rgb* fb, const Ring* rings, int n, uint32_t ms, uint8_t pal, uint8_t bright,
                      int width, int unitsPerSecond) {
    for (int r = 0; r < n; r++) {
        if (!rings[r].on) continue;
        const uint32_t age = ms - rings[r].start;
        if (age >= rings[r].life) continue;
        const int radius = age * unitsPerSecond / 1000;
        const uint8_t fade = 255 - age * 255 / rings[r].life;
        for (int i = 0; i < LED_COUNT; i++) {
            const int diff = abs(int(dist(gPx[i] - rings[r].x, gPy[i] - rings[r].y)) - radius);
            if (diff >= width) continue;
            const uint8_t a = scale8((width - diff) * 255 / width, fade);
            fb[i] = add(fb[i], palette(pal, rings[r].col, scale8(a, bright)));
        }
    }
}

static Ring rings[6];

static void ripples(Rgb* fb, const Ctx& c) {
    static uint32_t nextAt = 0;
    const uint32_t ms = c.in.ms;
    if (int32_t(ms - nextAt) >= 0) {
        for (auto& r : rings)
            if (!r.on || ms - r.start >= r.life) {
                const int i = rand32() % LED_COUNT;
                r = Ring{ms, 2400, gPx[i], gPy[i], uint16_t(rand32()), true};
                break;
            }
        nextAt = ms + randRange(300, 2600 - c.look.speed * 20);
    }
    memset(fb, 0, sizeof(Rgb) * LED_COUNT);
    drawRings(fb, rings, 6, ms, c.look.pal, c.look.backBright, 150 + c.look.scale * 4, 1000 + c.look.speed * 25);
}

// --- stars ---------------------------------------------------------------------------------

static uint8_t starPh[LED_COUNT], starCol[LED_COUNT];

// Balls light up quickly and fade slowly; pal 255 = white.
static void stars(Rgb* fb, uint8_t pal, uint8_t bright, uint8_t density, uint8_t step, bool over) {
    for (int i = 0; i < LED_COUNT; i++) {
        if (starPh[i]) {
            starPh[i] = starPh[i] + step < 256 ? starPh[i] + step : 0;
        } else if (rand32() % 10000 < density) {
            starPh[i] = 1;
            starCol[i] = rand8();
        }
        const uint8_t ph = starPh[i];
        const uint8_t v = ph == 0 ? 0 : ph < 48 ? ph * 255 / 48 : (255 - ph) * 255 / 207;
        const Rgb col = pal == 255 ? rgb(255, 240, 220) : palette(pal, starCol[i] << 8);
        const Rgb s = scale(col, scale8(v, bright));
        fb[i] = over ? add(fb[i], s) : s;
    }
}

void drawStarsOver(Rgb* fb, uint8_t density, uint8_t bright) { stars(fb, 255, bright, density, 2, true); }

// --- rain and snow -------------------------------------------------------------------------

struct Drip {
    int8_t gx, row, dir;
    uint8_t col;
    bool on;
};
static Drip drips[20];
static Rgb trail[LED_COUNT];

static void rain(Rgb* fb, uint8_t pal, uint8_t bright, uint8_t speed, uint8_t scl, uint32_t ms, bool snow) {
    static uint32_t stepAt = 0;
    const uint8_t fadeBy = snow ? 225 : 200 + scl / 2;
    for (auto& t : trail) t = scale(t, fadeBy);
    const uint32_t interval = (snow ? 3 : 1) * (150 - speed);
    if (ms - stepAt >= interval) {
        stepAt = ms;
        for (auto& d : drips) {
            if (!d.on) continue;
            if (snow && rand8() < 128) d.dir = -d.dir;
            int gx = d.gx + d.dir;
            if (ledAt(gx, d.row + 1) < 0) gx = d.gx - d.dir;
            d.row++;
            d.gx = gx;
            d.dir = -d.dir;
            if (ledAt(d.gx, d.row) < 0) d.on = false;
        }
        const int chance = snow ? 90 : 60 + scl * 2;  // per 256, twice a step
        for (int k = 0; k < 2; k++)
            if (rand8() < chance)
                for (auto& d : drips)
                    if (!d.on) {
                        const int gx = 3 + 2 * (rand32() % 17);  // top row: odd gx 3..35
                        d = Drip{int8_t(gx), 0, int8_t(rand8() & 1 ? 1 : -1), rand8(), true};
                        break;
                    }
        for (auto& d : drips)
            if (d.on) {
                const int i = ledAt(d.gx, d.row);
                if (i >= 0) trail[i] = pal == 255 ? rgb(230, 240, 255) : palette(pal, d.col << 8);
            }
    }
    for (int i = 0; i < LED_COUNT; i++) fb[i] = scale(trail[i], bright);
}

// --- lava lamp -------------------------------------------------------------------------------

static void lava(Rgb* fb, const Ctx& c) {
    static const uint16_t fx[5] = {7, 11, 5, 13, 9}, fy[5] = {13, 7, 11, 5, 17};
    static const uint16_t ph[5] = {0, 20000, 41000, 9000, 52000};
    const uint32_t t = c.count / 4;
    int bx[5], by[5];
    for (int b = 0; b < 5; b++) {
        bx[b] = kFieldW / 2 + int32_t(sin16(t * fx[b] + ph[b])) * (kFieldW / 2) / 32768;
        by[b] = kFieldH / 2 + int32_t(sin16(t * fy[b] + ph[b] * 3)) * (kFieldH / 2 + 150) / 32768;
    }
    const uint32_t r = 200 + c.look.scale * 4;
    const uint32_t r2 = r * r;
    for (int i = 0; i < LED_COUNT; i++) {
        uint32_t f = 0;
        for (int b = 0; b < 5; b++) {
            const int dx = gPx[i] - bx[b], dy = gPy[i] - by[b];
            f += r2 / ((uint32_t(dx * dx) + uint32_t(dy * dy)) / 64 + 1);
        }
        // a soft threshold keeps the blobs apart from the dark field
        const uint32_t v = f < 40 ? 0 : f > 125 ? 255 : (f - 40) * 3;
        fb[i] = palette(c.look.pal, v * 240, c.look.backBright);
    }
}

// --- sky -------------------------------------------------------------------------------------------

// Sun elevation in degrees; hourAngle in degrees, negative before noon.
float sunElevation(time_t utc, float lat, float lon, float* hourAngle) {
    const float rad = 0.01745329f;
    const double d = double(utc) / 86400.0 - 10957.5;  // days since J2000
    const float g = fmod(357.529 + 0.98560028 * d, 360.0) * rad;
    const float q = fmod(280.459 + 0.98564736 * d, 360.0);
    const float L = (q + 1.915f * sinf(g) + 0.020f * sinf(2 * g)) * rad;
    const float e = (23.439f - 0.00000036f * float(d)) * rad;
    const float ra = atan2f(cosf(e) * sinf(L), cosf(L)) / rad;
    const float dec = asinf(sinf(e) * sinf(L));
    const float gmst = fmod(18.697374558 + 24.06570982441908 * d, 24.0);
    float ha = fmodf(gmst * 15.0f + lon - ra, 360.0f);
    if (ha < -180) ha += 360;
    if (ha > 180) ha -= 360;
    if (hourAngle) *hourAngle = ha;
    const float la = lat * rad;
    return asinf(sinf(la) * sinf(dec) + cosf(la) * cosf(dec) * cosf(ha * rad)) / rad;
}

static void sky(Rgb* fb, const Ctx& c) {
    struct Key {
        float elev;
        uint32_t top, bottom;
    };
    static const Key keys[] = {
        {-18, 0x000004, 0x01020a}, {-8, 0x050a26, 0x24102c}, {-2, 0x121c4c, 0x9a3018},
        {3, 0x2846a0, 0xff6a10},   {10, 0x3a74d8, 0xffae60}, {25, 0x1e5aff, 0x78b4ff},
    };
    static time_t sunAt = 0;
    static float elev = 0, ha = 0;
    if (c.in.utc != sunAt) {
        sunAt = c.in.utc;
        elev = sunElevation(c.in.utc, c.cfg.lat, c.cfg.lon, &ha);
    }
    const int n = sizeof(keys) / sizeof(keys[0]);
    Rgb top = rgb(keys[0].top), bottom = rgb(keys[0].bottom);
    if (elev >= keys[n - 1].elev) {
        top = rgb(keys[n - 1].top);
        bottom = rgb(keys[n - 1].bottom);
    } else {
        for (int k = 0; k + 1 < n; k++)
            if (elev >= keys[k].elev && elev < keys[k + 1].elev) {
                const uint8_t f = (elev - keys[k].elev) * 255 / (keys[k + 1].elev - keys[k].elev);
                top = blend(rgb(keys[k].top), rgb(keys[k + 1].top), f);
                bottom = blend(rgb(keys[k].bottom), rgb(keys[k + 1].bottom), f);
            }
    }
    for (int i = 0; i < LED_COUNT; i++)
        fb[i] = scale(blend(top, bottom, gRow[i] * 255 / (XY_H - 1)), c.look.backBright);

    if (elev > -5) {  // the sun: west is on the right
        // summer days span about +-130 degrees of hour angle; keep the sun on the clock
        const float fx = fminf(fmaxf(0.5f + ha / 260.0f, 0.0f), 1.0f);
        const float fy = fminf(elev / 40.0f, 1.0f);
        const int sx = int(fx * kFieldW);
        const int sy = int(kFieldH - fy * kFieldH);
        const int rad = 650;
        for (int i = 0; i < LED_COUNT; i++) {
            const int d = dist(gPx[i] - sx, gPy[i] - sy);
            if (d < rad) fb[i] = add(fb[i], scale(rgb(255, 190, 90), scale8((rad - d) * 255 / rad, c.look.backBright)));
        }
    }
    if (elev < -6) drawStarsOver(fb, 20, c.look.backBright);
}

// --- Game of Life, hexagonal B2/S34 ------------------------------------------------------------

static void life(Rgb* fb, const Ctx& c) {
    static bool alive[LED_COUNT];
    static uint8_t lvl[LED_COUNT], age[LED_COUNT];
    static uint32_t stepAt = 0, hist[6];
    static uint8_t histPos = 0, stuck = 0;
    static bool seeded = false;
    auto reseed = [] {
        for (int i = 0; i < LED_COUNT; i++) {
            alive[i] = rand8() < 85;
            age[i] = 0;
        }
        stuck = 0;
    };
    if (!seeded) {
        reseed();
        seeded = true;
    }
    if (c.in.ms - stepAt >= uint32_t(1500 - c.look.speed * 13)) {
        stepAt = c.in.ms;
        bool next[LED_COUNT];
        uint32_t h = 2166136261u;
        int pop = 0;
        for (int i = 0; i < LED_COUNT; i++) {
            int n = 0;
            for (int d = 0; d < 6; d++) n += gNb[i][d] != kNone && alive[gNb[i][d]];
            next[i] = alive[i] ? (n == 3 || n == 4) : n == 2;
        }
        for (int i = 0; i < LED_COUNT; i++) {
            age[i] = next[i] ? (alive[i] ? qadd8(age[i], 1) : 0) : age[i];
            alive[i] = next[i];
            pop += alive[i];
            h = (h ^ (alive[i] ? i + 1 : 0)) * 16777619u;
        }
        bool repeat = false;
        for (uint32_t v : hist) repeat |= v == h;
        hist[histPos++ % 6] = h;
        stuck = repeat ? stuck + 1 : 0;
        if (pop < 3 || stuck > 8) reseed();
    }
    for (int i = 0; i < LED_COUNT; i++) {
        lvl[i] = alive[i] ? qadd8(lvl[i], 16) : qsub8(lvl[i], 10);
        fb[i] = palette(c.look.pal, uint16_t(age[i] * 3000 + c.look.scale * 600), scale8(lvl[i], c.look.backBright));
    }
}

// --- hourglass ------------------------------------------------------------------------------------

static void hourglass(Rgb* fb, const Ctx& c) {
    const uint32_t msInHour = (uint32_t(c.in.minute) * 60 + c.in.second) * 1000 + c.in.milli;
    const uint32_t n256 = uint64_t(msInHour) * LED_COUNT * 256 / 3600000;
    const int full = n256 >> 8;
    memset(fb, 0, sizeof(Rgb) * LED_COUNT);
    for (int k = 0; k <= full && k < LED_COUNT; k++) {
        const uint8_t b = k < full ? c.look.backBright : scale8(n256 & 255, c.look.backBright);
        fb[gSand[k]] = palette(c.look.pal, uint16_t(k * 512 * (c.look.scale + 10) / 60 + c.count), b);
    }
    // a grain falls from the top middle to the pile once a second
    if (full < LED_COUNT) {
        const int target = gRow[gSand[full]];
        const int row = c.in.milli * (target + 1) / 1000;
        if (row < target) {
            const int i = ledAt((19 + row) & 1 ? 19 : 18, row);
            if (i >= 0) fb[i] = palette(c.look.pal, uint16_t(full * 512 + c.count), c.look.backBright / 2);
        }
    }
}

// --- weather --------------------------------------------------------------------------------------

static void weather(Rgb* fb, const Ctx& c) {
    const Weather& w = c.in.weather;
    const uint8_t code = w.valid ? w.code : 0;
    const uint8_t b = c.look.backBright;
    if (code <= 1) {
        sky(fb, c);
    } else if (code <= 48) {  // cloudy, fog
        noise(fb, 12, scale8(b, 160), 30, c.in.ms / 64 * 15);
    } else if ((code >= 71 && code <= 77) || code == 85 || code == 86) {  // snow
        rain(fb, 255, b, 60, 50, c.in.ms, true);
    } else {  // drizzle, rain, showers, thunderstorm
        rain(fb, 7, b, 90, 40, c.in.ms, false);
        if (code >= 95) {
            static uint32_t flashAt = 0;
            if (c.in.ms - flashAt > 4000 && rand32() % 400 == 0) flashAt = c.in.ms;
            const uint32_t age = c.in.ms - flashAt;
            if (age < 250 && (age < 60 || age > 140))
                for (int i = 0; i < LED_COUNT; i++) fb[i] = add(fb[i], scale(rgb(200, 200, 255), b));
        }
    }
}

// --- dispatch ---------------------------------------------------------------------------------------

static void drawOne(uint8_t back, const Ctx& c, Rgb* fb) {
    const Look& l = c.look;
    switch (back) {
        case kBackGradient: gradient(fb, l.pal, l.backBright, l.scale, l.angle, c.count); break;
        case kBackNoise: noise(fb, l.pal, l.backBright, l.scale, c.count); break;
        case kBackFire: fire(fb, c); break;
        case kBackPlasma: plasma(fb, c); break;
        case kBackRipples: ripples(fb, c); break;
        case kBackStars: stars(fb, l.pal, l.backBright, l.scale, 1 + l.speed / 12, false); break;
        case kBackRain: rain(fb, l.pal, l.backBright, l.speed, l.scale, c.in.ms, false); break;
        case kBackLava: lava(fb, c); break;
        case kBackSky: sky(fb, c); break;
        case kBackLife: life(fb, c); break;
        case kBackHourglass: hourglass(fb, c); break;
        case kBackWeather: weather(fb, c); break;
        default: memset(fb, 0, sizeof(Rgb) * LED_COUNT); break;
    }
}

// Fire, stars and rain build up from a dark field. When one of them comes
// on (or back after the night or a chime), a few seconds of it run at once,
// so it appears already going.
void drawBackground(uint8_t back, const Ctx& c, Rgb* fb) {
    static uint8_t lastBack = 255;
    static uint32_t lastMs = 0;
    const bool fresh = back != lastBack || c.in.ms - lastMs > 1000;
    lastBack = back;
    lastMs = c.in.ms;
    if (fresh && (back == kBackFire || back == kBackStars || back == kBackRain || back == kBackWeather)) {
        FrameInput in = c.in;
        const Ctx warm{c.look, in, c.cfg, c.count};
        for (int k = 100; k > 0; k--) {
            in.ms = c.in.ms - uint32_t(k) * 40;
            drawOne(back, warm, fb);
        }
    }
    drawOne(back, c, fb);
}

// --- hourly chime ----------------------------------------------------------------------------------

void drawChime(uint8_t kind, uint32_t elapsed, Rgb* fb) {
    memset(fb, 0, sizeof(Rgb) * LED_COUNT);
    if (kind == kChimeWave) {
        // a rainbow band sweeps right and back
        const uint32_t half = 2000;
        const uint32_t e = elapsed < half ? elapsed : 2 * half - elapsed % (2 * half);
        const int x = -700 + int(e) * (kFieldW + 1400) / int(half);
        for (int i = 0; i < LED_COUNT; i++) {
            const int d = abs(gPx[i] - x);
            if (d < 700) fb[i] = hsv8(uint8_t(gPx[i] / 20 + elapsed / 8), 255, (700 - d) * 255 / 700);
        }
        return;
    }
    // fireworks: bursts at fixed times with sparkles inside each ring
    static Ring bursts[5];
    static uint32_t last = 0;
    if (elapsed < last)
        for (auto& b : bursts) b.on = false;  // a new chime
    last = elapsed;
    for (int b = 0; b < 5; b++) {
        const uint32_t at = b * 650;
        if (elapsed < at) {
            bursts[b].on = false;
            continue;
        }
        if (!bursts[b].on) {
            const int i = 20 + rand32() % (LED_COUNT - 40);
            bursts[b] = Ring{at, 1400, gPx[i], gPy[i], uint16_t(rand32()), true};
        }
        const uint32_t age = elapsed - at;
        if (age >= bursts[b].life) continue;
        const int radius = age * 2200 / 1000;
        for (int i = 0; i < LED_COUNT; i++) {
            const int d = dist(gPx[i] - bursts[b].x, gPy[i] - bursts[b].y);
            if (d < radius && hash8(i * 7 + b, elapsed / 60) < 40) {
                const uint8_t v = 255 - age * 255 / bursts[b].life;
                fb[i] = add(fb[i], palette(9, bursts[b].col + d * 20, v));
            }
        }
    }
    drawRings(fb, bursts, 5, elapsed, 9, 255, 220, 2200);
}
