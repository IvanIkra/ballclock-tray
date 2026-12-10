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

// --- heart ---------------------------------------------------------------------------------------

// A soft bump 0..1..0 over [at, at + len) ms.
static float bump(uint32_t t, uint32_t at, uint32_t len) {
    return t < at || t >= at + len ? 0.0f : sinf(3.14159265f * float(t - at) / float(len));
}

// A heart in the middle beats (two pulses, as a real one): it brightens,
// a glow flares around it, and a ring goes out with every beat. The 7 rows
// are too few for a drawn outline to read, so the heart is laid out ball by
// ball, half-pitch columns from the middle (gx 19).
static void heart(Rgb* fb, const Ctx& c) {
    static const int8_t kRows[7][7] = {
        {-4, -2, 2, 4, 99},          // two lobes
        {-5, -3, -1, 1, 3, 5, 99},  // the widest row
        {-4, -2, 0, 2, 4, 99},
        {-3, -1, 1, 3, 99},
        {-2, 0, 2, 99},
        {-1, 1, 99},
        {0, 99},  // the point
    };
    static bool inside[LED_COUNT], ready = false;
    if (!ready) {
        for (int row = 0; row < 7; row++)
            for (int k = 0; kRows[row][k] != 99; k++) {
                const int i = ledAt(19 + kRows[row][k], row);
                if (i >= 0) inside[i] = true;
            }
        ready = true;
    }
    const uint32_t period = 1700 - c.look.speed * 10;  // 0.7..1.7 s
    const uint32_t ph = c.in.ms % period;
    float beat = bump(ph, 0, 170) + 0.55f * bump(ph, 230, 200);
    if (beat > 1) beat = 1;
    const int cx = 19 * (kPitch / 2), cy = 3 * kRowPitch;
    const uint8_t b = c.look.backBright;
    memset(fb, 0, sizeof(Rgb) * LED_COUNT);
    // rings from the last beats, fading as they spread; Size sets how wide
    const int width = 160 + c.look.scale * 3;
    for (int k = 0; k < 3; k++) {
        const uint32_t age = ph + k * period;
        if (age >= 2400) continue;
        const int radius = 700 + int(age) * 1200 / 1000;
        const uint8_t fade = scale8(255 - age * 255 / 2400, 120);
        for (int i = 0; i < LED_COUNT; i++) {
            const int diff = abs(int(dist(gPx[i] - cx, (gPy[i] - cy) * 2)) - radius);
            if (diff < width)
                fb[i] = add(fb[i], palette(c.look.pal, 4000, scale8(scale8((width - diff) * 255 / width, fade), b)));
        }
    }
    const uint8_t level = uint8_t(150 + 105 * beat);
    for (int i = 0; i < LED_COUNT; i++) {
        if (inside[i]) {
            fb[i] = palette(c.look.pal, uint16_t(gRow[i] * 1500 + 2000), scale8(level, b));  // the first part of the palette
            continue;
        }
        bool near = false;
        for (int d = 0; d < 6; d++) near |= gNb[i][d] != kNone && inside[gNb[i][d]];
        if (near) fb[i] = add(fb[i], palette(c.look.pal, 4000, scale8(uint8_t(15 + 80 * beat), b)));
    }
}

// --- fireflies -----------------------------------------------------------------------------------

// Lights drifting along noise paths, each glowing up and dimming at its own pace.
static void fireflies(Rgb* fb, const Ctx& c) {
    memset(fb, 0, sizeof(Rgb) * LED_COUNT);
    const int n = 5 + c.look.scale / 9;  // 5..16
    const uint32_t z = c.count * 12;
    for (int k = 0; k < n; k++) {
        const int32_t nx = int32_t(noise16(uint32_t(k) * 0x50000 + 0x100000, 0x80000, z)) - 32768;
        const int32_t ny = int32_t(noise16(0x80000, uint32_t(k) * 0x50000 + 0x300000, z + 0x200000)) - 32768;
        int x = kFieldW / 2 + nx * kFieldW / 26000, y = kFieldH / 2 + ny * kFieldH / 20000;
        x = x < 0 ? 0 : x > kFieldW ? kFieldW : x;
        y = y < 0 ? 0 : y > kFieldH ? kFieldH : y;
        // blinking: a slow swell with a dim rest, a different period for each
        const uint32_t period = 2600 + hash8(k, 1) * 12;
        const int s = sin16(uint16_t((c.in.ms + hash8(k, 2) * 40) % period * 65536 / period));
        const uint8_t level = s > 0 ? 30 + uint8_t(uint32_t(s) * s / 32767 * 225 / 32767) : 30;
        // the bright half of the palette: its start is often black
        const Rgb col = palette(c.look.pal, uint16_t(30000 + k * 30000 / n), scale8(level, c.look.backBright));
        for (int i = 0; i < LED_COUNT; i++) {
            const int d = dist(gPx[i] - x, gPy[i] - y);
            if (d >= 340) continue;
            const uint8_t a = uint8_t(255 - d * d * 255 / (340 * 340));
            fb[i] = add(fb[i], scale(col, a));
        }
    }
}

// --- swirl ---------------------------------------------------------------------------------------

// Spiral arms of the palette turning around the middle.
static void swirl(Rgb* fb, const Ctx& c) {
    const int arms = 1 + c.look.scale / 34;  // 1..3
    const float t = float(c.count) * 0.0025f;
    for (int i = 0; i < LED_COUNT; i++) {
        const float dx = gPx[i] - kFieldW / 2, dy = (gPy[i] - kFieldH / 2) * 2.0f;
        const float a = atan2f(dy, dx), r = sqrtf(dx * dx + dy * dy) * 0.0016f;
        const float w = a * arms + r - t;
        const float arm = 0.5f + 0.5f * sinf(w);  // bright arms, dark between
        const uint8_t v = uint8_t(25 + 230 * arm * arm);
        fb[i] = palette(c.look.pal, uint16_t(int32_t(w * 65536.0f / 6.2831853f / arms) + int32_t(r * 4000)),
                        scale8(v, c.look.backBright));
    }
}

// --- snake ---------------------------------------------------------------------------------------

// A snake that finds its way to the food on the ball grid. It grows with
// every bite; when it is stuck or long enough it blinks and starts again.
static void snake(Rgb* fb, const Ctx& c) {
    static uint8_t body[LED_COUNT];  // body[0] = head
    static int len = 0;
    static int food = -1;
    static uint32_t stepAt = 0, overAt = 0;
    static Rgb trace[LED_COUNT];
    bool taken[LED_COUNT];
    auto freeBall = [&]() {
        int i, tries = 0;
        do i = rand32() % LED_COUNT;
        while (taken[i] && ++tries < 500);
        return i;
    };
    auto mark = [&]() {
        memset(taken, 0, sizeof(taken));
        for (int k = 0; k < len; k++) taken[body[k]] = true;
    };
    const int maxLen = 12 + c.look.scale * 3 / 5;  // 12..72
    if (!len) {
        len = 3;
        body[0] = ledAt(20, 3);  // the middle ball
        body[1] = gNb[body[0]][kW];
        body[2] = gNb[body[1]][kW];
        mark();
        food = freeBall();
    }
    mark();
    const uint32_t ms = c.in.ms;
    if (overAt) {
        if (ms - overAt >= 1500) {  // start again
            overAt = 0;
            len = 0;
            memset(trace, 0, sizeof(trace));
        }
    } else if (ms - stepAt >= uint32_t(280 - c.look.speed * 2)) {
        stepAt = ms;
        // breadth-first search from the food, so each ball knows its way there;
        // the tail moves on, so its ball counts as free
        uint8_t far[LED_COUNT];
        memset(far, 255, sizeof(far));
        uint8_t queue[LED_COUNT];
        int qh = 0, qt = 0;
        far[food] = 0;
        queue[qt++] = food;
        while (qh < qt) {
            const int i = queue[qh++];
            for (int d = 0; d < 6; d++) {
                const int j = gNb[i][d];
                if (j == kNone || far[j] != 255 || (taken[j] && j != body[len - 1])) continue;
                far[j] = far[i] + 1;
                queue[qt++] = j;
            }
        }
        int next = -1, best = 255;
        for (int d = 0; d < 6; d++) {
            const int j = gNb[body[0]][d];
            if (j == kNone || (taken[j] && j != body[len - 1])) continue;
            if (far[j] < best) best = far[j], next = j;
        }
        if (next < 0)
            for (int d = 0; d < 6 && next < 0; d++) {  // no way to the food: any free ball
                const int j = gNb[body[0]][d];
                if (j != kNone && !taken[j]) next = j;
            }
        if (next < 0) {
            overAt = ms;
        } else {
            const bool bite = next == food;
            if (bite && len < LED_COUNT) len++;
            memmove(body + 1, body, len - 1);
            body[0] = next;
            mark();
            if (bite) {
                if (len >= maxLen) overAt = ms;
                else food = freeBall();
            }
        }
    }
    for (auto& t : trace) t = scale(t, 215);
    const bool blinkOff = overAt && (ms - overAt) / 180 % 2;
    if (!blinkOff)
        for (int k = 0; k < len; k++)
            trace[body[k]] = palette(c.look.pal, uint16_t(k * 2200 + c.count * 3), k ? 255 - k * 150 / len : 255);
    for (int i = 0; i < LED_COUNT; i++) fb[i] = scale(trace[i], c.look.backBright);
    if (!overAt && food >= 0) {
        const uint8_t v = 150 + scale8(sin16(ms * 40) / 256 + 128, 105);
        fb[food] = scale(rgb(255, 250, 235), scale8(v, c.look.backBright));
    }
}

// --- bounce --------------------------------------------------------------------------------------

// Balls of light flying straight and bouncing off the six sides, with trails.
static void bounce(Rgb* fb, const Ctx& c) {
    struct Ball {
        float x, y, vx, vy;
    };
    static Ball balls[6];
    static int count = 0;
    static uint32_t lastMs = 0;
    static Rgb trace[LED_COUNT];
    const int n = 2 + c.look.scale / 25;  // 2..6
    const float speed = 0.35f + c.look.speed * 0.012f;  // position units per ms
    while (count < n) {
        Ball& b = balls[count++];
        const float a = (rand32() % 6283) / 1000.0f;
        b = Ball{float(kFieldW / 2 + int(rand32() % 1200) - 600), float(kFieldH / 2), cosf(a), sinf(a)};
    }
    count = n;
    const uint32_t dt = c.in.ms - lastMs > 100 ? 20 : c.in.ms - lastMs;
    lastMs = c.in.ms;
    const float cy = kFieldH / 2.0f, slope = float(kPitch / 2) / kRowPitch;  // the slanted sides
    const float nx = 0.866f, ny = 0.5f;  // inward normal of the upper left side, roughly
    for (int k = 0; k < n; k++) {
        Ball& b = balls[k];
        const float m = sqrtf(b.vx * b.vx + b.vy * b.vy);
        b.x += b.vx / m * speed * dt;
        b.y += b.vy / m * speed * dt;
        if (b.y < 0) b.y = 0, b.vy = fabsf(b.vy);
        if (b.y > kFieldH) b.y = kFieldH, b.vy = -fabsf(b.vy);
        const float inset = fabsf(b.y - cy) * slope;
        for (int side = 0; side < 2; side++) {
            const bool left = side == 0;
            if (left ? b.x >= inset : b.x <= kFieldW - inset) continue;
            const float sx = left ? nx : -nx, sy = b.y < cy ? ny : -ny;  // inward normal
            const float dot = b.vx * sx + b.vy * sy;
            if (dot < 0) b.vx -= 2 * dot * sx, b.vy -= 2 * dot * sy;
            b.x = left ? inset : kFieldW - inset;
        }
    }
    for (auto& t : trace) t = scale(t, 205);
    for (int k = 0; k < n; k++) {
        const Rgb col = palette(c.look.pal, uint16_t(k * 65536 / n));
        for (int i = 0; i < LED_COUNT; i++) {
            const int d = dist(gPx[i] - int(balls[k].x), gPy[i] - int(balls[k].y));
            if (d >= 300) continue;
            const Rgb s = scale(col, uint8_t(255 - d * d * 255 / (300 * 300)));
            trace[i] = Rgb{max8(trace[i].r, s.r), max8(trace[i].g, s.g), max8(trace[i].b, s.b)};
        }
    }
    for (int i = 0; i < LED_COUNT; i++) fb[i] = scale(trace[i], c.look.backBright);
}

// --- equalizer -----------------------------------------------------------------------------------

// Bars in 20 columns jumping as to music: a beat kicks the low end on the
// left, noise moves the rest; a peak ball on each bar falls slowly.
static void equalizer(Rgb* fb, const Ctx& c) {
    static float level[20], peak[20];
    static uint32_t lastMs = 0, peakAt[20];
    const uint32_t ms = c.in.ms;
    const float dt = (ms - lastMs > 100 ? 20 : ms - lastMs) / 1000.0f;
    lastMs = ms;
    const uint32_t period = 800 - c.look.speed * 4;  // the beat, 0.4..0.8 s
    const float kick = expf(-float(ms % period) / 140.0f);
    for (int k = 0; k < 20; k++) {
        const float n = (noise16(uint32_t(k) * 0x9000 + 0x100000, 0x40000, ms * 90) - 32768) / 16000.0f;
        const float bass = k < 8 ? (8 - k) / 8.0f : 0.0f;
        float target = 1.8f + n * (3.0f + c.look.scale / 25.0f) + kick * bass * 3.5f + (k % 3 == 1 ? kick : 0);
        target = target < 0.3f ? 0.3f : target > 7 ? 7 : target;
        level[k] = fmaxf(target, level[k] - 9.0f * dt);  // jumps up, sinks slower
        if (level[k] >= peak[k]) peak[k] = level[k], peakAt[k] = ms;
        else if (ms - peakAt[k] > 300) peak[k] -= 2.5f * dt;
    }
    memset(fb, 0, sizeof(Rgb) * LED_COUNT);
    for (int i = 0; i < LED_COUNT; i++) {
        const int k = gGx[i] / 2, h = XY_H - 1 - gRow[i];  // h = 0 at the bottom
        const Rgb col = palette(c.look.pal, uint16_t(h * 7000 + 14000));  // past the dark start
        if (h < int(level[k])) fb[i] = scale(col, c.look.backBright);
        else if (h < level[k] + 1) fb[i] = scale(col, scale8(uint8_t((level[k] - h) * 255), c.look.backBright));
        else if (h == int(peak[k]) && peak[k] > 1) fb[i] = scale(rgb(255, 245, 230), scale8(150, c.look.backBright));
    }
}

// --- mood light ----------------------------------------------------------------------------------

// The whole clock in one colour drifting slowly through the palette, a
// little lighter in the middle: a lamp more than a show.
static void mood(Rgb* fb, const Ctx& c) {
    const uint16_t base = uint16_t(c.count * 3);
    const uint8_t breath = 225 + scale8(sin16(c.in.ms * 5) / 256 + 128, 30);
    for (int i = 0; i < LED_COUNT; i++) {
        const int dx = abs(gPx[i] - kFieldW / 2);
        const uint16_t idx = base + uint16_t(dx * c.look.scale / 40);
        fb[i] = palette(c.look.pal, idx, scale8(scale8(255 - dx * 60 / (kFieldW / 2), breath), c.look.backBright));
    }
}

// --- animations made to be watched on their own ------------------------------------------
// They keep no state: each frame follows from the time alone, so the settings
// page draws the same moving picture (backAt in page.h). Phases are worked out
// in double and wrapped before they meet the per-ball float maths: a float
// holds milliseconds exactly only for the first few hours after power-on.

static constexpr float kTau = 6.2831853f;

static float clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float wrap(double x, double period) { return float(fmod(x, period)); }
static float fracd(double x) { return float(x - floor(x)); }

// A palette colour scaled by `v` (0..1) and the background level.
static Rgb palv(const Ctx& c, float idx, float v) {
    return palette(c.look.pal, uint16_t(int32_t(idx)), scale8(uint8_t(clamp01(v) * 255), c.look.backBright));
}
static Rgb white(float v, uint8_t bright) { return scale(rgb(255, 255, 255), scale8(uint8_t(clamp01(v) * 255), bright)); }

// Falling code: a bright head in each of the 20 columns, its trail fading behind.
static void codeRain(Rgb* fb, const Ctx& c) {
    const int len = 3 + c.look.scale / 20;  // 3..8 balls
    float head[20];
    for (int k = 0; k < 20; k++) {
        const double v = (2.0 + c.look.speed * 0.1) * (0.6 + hash8(k, 1) / 320.0);  // rows a second
        head[k] = wrap(c.in.ms / 1000.0 * v + hash8(k, 3), 7.0 + len + hash8(k, 2) % 6) - 1;
    }
    for (int i = 0; i < LED_COUNT; i++) {
        const float d = head[gGx[i] / 2] - gRow[i];
        if (d < -0.5f || d >= len) fb[i] = Rgb{0, 0, 0};
        else if (d < 0.5f) fb[i] = blend(palv(c, 30000, 1), white(1, c.look.backBright), 150);
        else fb[i] = palv(c, 18000 + d * 3000, (1 - d / len) * (1 - d / len));
    }
}

// Shooting stars across the clock, top right to bottom left, each in its own colour.
static void meteors(Rgb* fb, const Ctx& c) {
    const int n = 2 + c.look.scale / 25;  // 2..6
    const double period = 3200.0 - c.look.speed * 22;
    const float dx = -0.8f, dy = 0.6f, trail = 900.0f + c.look.scale * 10;
    memset(fb, 0, sizeof(Rgb) * LED_COUNT);
    for (int m = 0; m < n; m++) {
        const double at = (double(c.in.ms) + m * period / n + hash8(m, 9) * 7) / period;
        const uint32_t e = uint32_t(at);
        const float f = fracd(at);
        const float hx = 1200.0f + hash8(m * 31 + e, 1) * 16.0f + dx * f * 5200, hy = -300.0f + dy * f * 5200;
        const float idx = hash8(m * 17 + e, 2) * 256.0f;
        for (int i = 0; i < LED_COUNT; i++) {
            const float px = gPx[i] - hx, py = gPy[i] - hy;
            const float along = -(px * dx + py * dy), across = fabsf(px * dy - py * dx);
            if (along < -150 || along > trail || across > 170) continue;
            const float v = sqrtf((1 - fmaxf(along, 0) / trail) * (1 - across / 170));
            fb[i] = add(fb[i], along < 120 ? blend(palv(c, idx, v), white(v, c.look.backBright), 120) : palv(c, idx, v * v));
        }
    }
}

// Waves folded into six mirrored slices around the middle.
static void kaleidoscope(Rgb* fb, const Ctx& c) {
    const double t = c.count * 0.004;
    const float turn = wrap(t * 0.15, kTau), p1 = wrap(t, kTau), p2 = wrap(t * 0.7, kTau), p3 = wrap(t * 1.3, kTau);
    const float shift = wrap(t * 3000, 65536);
    const float k = 0.0006f + c.look.scale * 0.000012f;
    const float slice = kTau / 6;
    for (int i = 0; i < LED_COUNT; i++) {
        const float dx = gPx[i] - kFieldW / 2.0f, dy = (gPy[i] - kFieldH / 2.0f) * 2.0f;
        const float r = sqrtf(dx * dx + dy * dy);
        float a = fmodf(atan2f(dy, dx) + 2 * kTau + turn, slice);
        if (a > slice / 2) a = slice - a;
        const float u = r * cosf(a) * k, w = r * sinf(a) * k;
        const float v = sinf(u * 3 + p1) + sinf(w * 5 - p2) + sinf((u + w) * 2 + p3);
        const float lit = 0.5f + v / 6;
        fb[i] = palv(c, v * 9000 + shift + r * 3, 0.15f + 0.85f * lit * lit);
    }
}

// A beam sweeping round the middle; blips light up as it passes and fade.
static void radar(Rgb* fb, const Ctx& c) {
    const double turn = c.in.ms * (0.15 + c.look.speed * 0.006) / 1000.0;  // turns so far
    const float beam = fracd(turn) * kTau;
    const float decay = 2.5f - c.look.scale * 0.02f;  // how fast the trail fades, per radian
    for (int i = 0; i < LED_COUNT; i++) {
        const float dx = gPx[i] - kFieldW / 2.0f, dy = gPy[i] - kFieldH / 2.0f;
        const float behind = fmodf(beam - atan2f(dy, dx) + 2 * kTau, kTau);
        Rgb col = palv(c, 20000, 0.08f + 0.92f * expf(-behind * decay));
        // blips: four balls a turn, glowing once the beam has passed them
        const uint32_t pass = uint32_t(turn) - (behind > beam ? 1 : 0);
        for (int b = 0; b < 4; b++)
            if (i == hash8(b * 13 + pass, 5) % LED_COUNT) col = add(col, palv(c, 52000, expf(-behind * 0.6f)));
        fb[i] = col;
    }
}

// Pendulums in the 20 columns, each a little faster than the one before:
// they fall out of step into waves and snakes and meet again.
static void pendulums(Rgb* fb, const Ctx& c) {
    const double cycle = 60.0 - c.look.speed * 0.45;  // seconds until they line up again
    const float width = 0.55f + c.look.scale * 0.012f;
    float y[20];
    for (int k = 0; k < 20; k++) y[k] = 3.0f + 3.2f * sinf(wrap(c.in.ms / 1000.0 * (10 + k) / cycle, 1) * kTau);
    for (int i = 0; i < LED_COUNT; i++) {
        const int k = gGx[i] / 2;
        const float v = 1 - fabsf(gRow[i] - y[k]) / width;
        fb[i] = v > 0 ? palv(c, k * 3200, v) : Rgb{0, 0, 0};
    }
}

// Bubbles rising from the bottom, wobbling, brighter at the rim.
static void bubbles(Rgb* fb, const Ctx& c) {
    const int n = 4 + c.look.scale / 12;  // 4..12
    memset(fb, 0, sizeof(Rgb) * LED_COUNT);
    for (int b = 0; b < n; b++) {
        const double period = (3500.0 + hash8(b, 1) * 14) * 60 / (20 + c.look.speed);
        const double at = (double(c.in.ms) + hash8(b, 2) * period / 255) / period;
        const uint32_t e = uint32_t(at);
        const float f = fracd(at);
        const float r = 170.0f + hash8(b * 7 + e, 3) * 0.7f;
        const float x = 300.0f + hash8(b * 7 + e, 4) * (kFieldW - 600) / 255.0f + sinf(f * 9 + b) * 180;
        const float y = kFieldH + r - f * (kFieldH + 2 * r);
        const float idx = hash8(b * 7 + e, 6) * 256.0f;
        for (int i = 0; i < LED_COUNT; i++) {
            const float d = sqrtf((gPx[i] - x) * (gPx[i] - x) + (gPy[i] - y) * (gPy[i] - y));
            if (d >= r + 60) continue;
            const float q = clamp01(d / r);
            fb[i] = add(fb[i], palv(c, idx, (0.2f + 0.8f * q * q * q) * (d > r ? (r + 60 - d) / 60 : 1)));
        }
    }
}

// Northern lights: curtains waving along the top, fading downwards.
static void aurora(Rgb* fb, const Ctx& c) {
    const double t = c.count * 0.003;
    const float q1 = wrap(t * 0.6, kTau), q2 = wrap(t * 0.3, kTau), q3 = wrap(t * 1.1, kTau), q4 = wrap(t * 0.4, kTau);
    const float shift = wrap(t * 600, 65536);
    const float k = 0.0009f + c.look.scale * 0.00002f;
    for (int i = 0; i < LED_COUNT; i++) {
        const float x = gPx[i] * k;
        const float w = 0.5f + 0.5f * sinf(x * 2.3f + q1 + 1.3f * sinf(x * 0.9f - q2));
        const float fold = 0.5f + 0.5f * sinf(x * 5.1f - q3);
        const float top = 1.6f + 1.2f * sinf(x * 1.7f + q4);  // where the curtain's hem is
        const float down = clamp01(1 - (gRow[i] - top) / 3.5f) * clamp01(gRow[i] + 1.5f - top * 0.2f);
        fb[i] = palv(c, gRow[i] * 4500 + w * 14000 + shift, down * (0.25f + 0.75f * w) * (0.6f + 0.4f * fold));
    }
}

// Stars rushing out of the middle, stretching into streaks as they come close.
static void warp(Rgb* fb, const Ctx& c) {
    const int n = 14 + c.look.scale / 4;  // 14..39
    const double period = 2400.0 - c.look.speed * 16;
    memset(fb, 0, sizeof(Rgb) * LED_COUNT);
    for (int s = 0; s < n; s++) {
        const double at = (double(c.in.ms) + hash8(s, 1) * period / 255) / period;
        const uint32_t e = uint32_t(at);
        const float f = fracd(at);
        const float a = hash8(s * 11 + e, 2) * kTau / 256;
        const float ca = cosf(a), sa = sinf(a);
        const float head = 150 + f * f * 3000, len = 80 + f * f * 900;
        const float idx = hash8(s * 11 + e, 3) * 256.0f;
        for (int i = 0; i < LED_COUNT; i++) {
            const float dx = gPx[i] - kFieldW / 2.0f, dy = (gPy[i] - kFieldH / 2.0f) * 2.2f;
            const float along = dx * ca + dy * sa, across = fabsf(dy * ca - dx * sa);
            if (across > 190 || along > head + 100 || along < head - len) continue;
            const float v = (0.3f + 0.7f * f) * (1 - across / 190) * (along > head ? (head + 100 - along) / 100 : 1);
            fb[i] = add(fb[i], blend(palv(c, idx, v), white(v, c.look.backBright), 110));
        }
    }
}

// Two strands twisting round each other, the one in front brighter, with rungs.
// The whole clock in one colour, a backlight: the look's angle is the hue and
// its size the saturation, so any colour fits in the look as it is.
static void solid(Rgb* fb, const Ctx& c) {
    const Rgb col = scale(hsv8(c.look.angle, uint8_t(c.look.scale * 255 / 100), 255), c.look.backBright);
    for (int i = 0; i < LED_COUNT; i++) fb[i] = col;
}

static void dna(Rgb* fb, const Ctx& c) {
    const float t = wrap(c.count * 0.006, kTau);
    const float k = 0.0011f + c.look.scale * 0.00002f;
    for (int i = 0; i < LED_COUNT; i++) {
        const float ph = gPx[i] * k - t;
        const float y1 = 3 + 2.6f * sinf(ph), y2 = 3 - 2.6f * sinf(ph);
        const float front = cosf(ph);  // > 0: strand 1 is in front
        const float d1 = fabsf(gRow[i] - y1), d2 = fabsf(gRow[i] - y2);
        Rgb col{0, 0, 0};
        if (d1 < 0.7f) col = add(col, palv(c, 9000, (1 - d1 / 0.7f) * (0.6f + 0.4f * front)));
        if (d2 < 0.7f) col = add(col, palv(c, 42000, (1 - d2 / 0.7f) * (0.6f - 0.4f * front)));
        // rungs on every fourth column, dim, between the strands
        const float lo = fminf(y1, y2), hi = fmaxf(y1, y2);
        if (gGx[i] / 2 % 4 == 0 && gRow[i] > lo + 0.6f && gRow[i] < hi - 0.6f) col = add(col, palv(c, 26000, 0.18f));
        fb[i] = col;
    }
}

// --- the owner's layered animations ----------------------------------------------------
// Each layer kind is worked out from the time alone, like the animations
// above, so the page's builder previews them with the same formulas (mixAt in
// page.h). `T` is the layer's own time in seconds, scaled by its speed.

static const Mix* gMixes[kMixSlots];

void engineSetMix(int slot, const Mix* mix) {
    if (slot >= 0 && slot < kMixSlots) gMixes[slot] = mix;
}

static float tri(double z) {
    const float f = fracd(z);
    return f < 0.5f ? f * 2 : 2 - f * 2;
}

static Rgb layerCol(const MixLayer& l, float idx, float v) {
    return palette(l.pal, uint16_t(int32_t(idx)), scale8(uint8_t(clamp01(v) * 255), l.bright));
}

// One layer into out[]; ms is the clock's millis().
static void drawLayer(const MixLayer& l, uint32_t ms, Rgb* out) {
    const double sp = l.speed / 50.0, T = ms / 1000.0 * sp, msp = ms * sp;
    const float a = l.angle * kTau / 256, dx = cosf(a), dy = sinf(a);
    const float W = kFieldW, H = kFieldH;
    memset(out, 0, sizeof(Rgb) * LED_COUNT);
    switch (l.kind) {
        case kMixWash: {
            const float shift = wrap(T * 4000, 65536);
            for (int i = 0; i < LED_COUNT; i++) out[i] = layerCol(l, shift + gPx[i] * l.amount * 0.15f, 1);
            break;
        }
        case kMixGradient: {
            const float shift = wrap(T * 8000, 65536), reps = 0.25f + l.size / 50.0f;
            for (int i = 0; i < LED_COUNT; i++) out[i] = layerCol(l, (gPx[i] * dx + gPy[i] * dy) / W * 65536 * reps + shift, 1);
            break;
        }
        case kMixWaves: {
            const float k = 0.0005f + (100 - l.size) * 0.00003f;
            const float p1 = wrap(T * 2, kTau), p2 = wrap(T * 1.6, kTau), p3 = wrap(T * 1.2, kTau), sh = wrap(T * 3000, 65536);
            for (int i = 0; i < LED_COUNT; i++) {
                const float v = sinf(gPx[i] * k + p1) + sinf(gPy[i] * k * 2.2f - p2) + sinf((gPx[i] + gPy[i]) * k * 0.7f + p3);
                out[i] = layerCol(l, v * 9000 + sh, 1 - l.amount / 100.0f * (0.5f - v / 6));
            }
            break;
        }
        case kMixClouds: {
            const float k = 0.0004f + (100 - l.size) * 0.00002f, gap = l.amount / 200.0f;
            const float q1 = wrap(T * 0.7, kTau), q2 = wrap(T * 0.4, kTau), q3 = wrap(T * 0.5, kTau), sh = wrap(T * 1500, 65536);
            for (int i = 0; i < LED_COUNT; i++) {
                const float x = gPx[i] * k, y = gPy[i] * k;
                const float v = sinf(x * 1.3f + q1 + sinf(y * 3 + q2)) + sinf(y * 2.6f - q3 + sinf(x * 0.8f));
                out[i] = layerCol(l, v * 12000 + sh, (0.5f + v / 4 - gap) / (1 - gap));
            }
            break;
        }
        case kMixSparkles: {
            const double period = 600.0 + l.size * 30;
            for (int i = 0; i < LED_COUNT; i++) {
                const double at = msp / period + hash8(i, 1) / 255.0;
                const uint32_t e = uint32_t(at);
                if (hash8(i * 3 + e, 2) >= 2 + l.amount * 1.3f) continue;
                const float f = fracd(at);
                out[i] = layerCol(l, hash8(i * 5 + e, 3) * 256.0f, f < 0.15f ? f / 0.15f : powf(1 - (f - 0.15f) / 0.85f, 2));
            }
            break;
        }
        case kMixComets: {
            const int n = 1 + l.amount / 15;
            const float trail = 300.0f + l.size * 15;
            const float spanA = W * fabsf(dx) + H * fabsf(dy) + 2 * trail + 400, spanX = H * fabsf(dx) + W * fabsf(dy);
            const double period = 3000.0;
            for (int k = 0; k < n; k++) {
                const double at = (msp + k * period / n + hash8(k, 9) * 13) / period;
                const uint32_t e = uint32_t(at);
                const float f = fracd(at), lane = (hash8(k * 7 + e, 1) / 255.0f - 0.5f) * spanX;
                const float hx = W / 2 + dx * (f - 0.5f) * spanA - dy * lane, hy = H / 2 + dy * (f - 0.5f) * spanA + dx * lane;
                const float idx = hash8(k * 7 + e, 2) * 256.0f;
                for (int i = 0; i < LED_COUNT; i++) {
                    const float px = gPx[i] - hx, py = gPy[i] - hy;
                    const float along = -(px * dx + py * dy), across = fabsf(px * dy - py * dx);
                    if (across >= 150 || along <= -150 || along >= trail) continue;
                    const float v = (along < 0 ? 1 + along / 150 : powf(1 - along / trail, 1.5f)) * (1 - across / 150);
                    out[i] = add(out[i], layerCol(l, idx + fmaxf(along, 0) * 8, v));
                }
            }
            break;
        }
        case kMixRings: {
            const int m = 1 + l.amount / 25;
            const float width = 120.0f + l.size * 4;
            for (int k = 0; k < m; k++) {
                const double at = msp / 2400.0 + double(k) / m;
                const uint32_t e = uint32_t(at);
                const float f = fracd(at), r = f * 2600;
                const int c = hash8(k * 7 + e, 4) % LED_COUNT;
                const float idx = hash8(k * 7 + e, 3) * 256.0f;
                for (int i = 0; i < LED_COUNT; i++) {
                    const float diff = fabsf(dist(gPx[i] - gPx[c], gPy[i] - gPy[c]) - r);
                    if (diff < width) out[i] = add(out[i], layerCol(l, idx, (1 - diff / width) * (1 - f)));
                }
            }
            break;
        }
        case kMixOrbits: {
            const int n = 1 + l.amount / 15;
            const float rx = (0.15f + l.size * 0.0075f) * W / 2, ry = rx * 0.27f;
            for (int k = 0; k < n; k++) {
                const float dir = k % 2 ? -1 : 1;
                const float th = dir * wrap(T * 1.5 * (1 + (k % 3) * 0.3), kTau) + k * kTau / n;
                for (int j = 0; j < 4; j++) {
                    const float t = th - dir * j * 0.15f;
                    const float bx = W / 2 + rx * cosf(t), by = H / 2 + ry * sinf(t);
                    for (int i = 0; i < LED_COUNT; i++) {
                        const float d2 = (gPx[i] - bx) * (gPx[i] - bx) + (gPy[i] - by) * (gPy[i] - by);
                        if (d2 >= 260.0f * 260) continue;
                        const Rgb s = layerCol(l, k * 65536.0f / n, (1 - d2 / (260.0f * 260)) * (1 - j * 0.25f));
                        out[i] = Rgb{max8(out[i].r, s.r), max8(out[i].g, s.g), max8(out[i].b, s.b)};
                    }
                }
            }
            break;
        }
        case kMixRain: {
            const int len = 1 + l.size / 25;
            const double cycle = 10.0 + len + (100 - l.amount) / 10.0;
            float head[20];
            uint32_t epoch[20];
            for (int k = 0; k < 20; k++) {
                const double at = ms / 1000.0 * (4 + hash8(k, 1) / 64.0) * sp + hash8(k, 3);
                epoch[k] = uint32_t(at / cycle);
                head[k] = float(at - epoch[k] * cycle) - 1;
            }
            for (int i = 0; i < LED_COUNT; i++) {
                const int k = gGx[i] / 2;
                if (hash8(k * 3 + epoch[k], 4) > 60 + l.amount * 2) continue;
                const float d = head[k] - gRow[i];
                if (d < -0.5f || d >= len) continue;
                out[i] = layerCol(l, hash8(k * 5 + epoch[k], 2) * 256.0f, d < 0.5f ? 1 : (1 - d / len) * (1 - d / len));
            }
            break;
        }
        case kMixScanner: {
            const int nb = 1 + l.amount / 34;
            const float width = 0.03f + l.size * 0.003f, span = W * fabsf(dx) + H * fabsf(dy);
            for (int i = 0; i < LED_COUNT; i++) {
                const float pr = ((gPx[i] - W / 2) * dx + (gPy[i] - H / 2) * dy) / span + 0.5f;
                float best = 0;
                int bj = 0;
                for (int j = 0; j < nb; j++) {
                    const float v = 1 - fabsf(pr - tri(T * 0.25 + double(j) / nb)) / width;
                    if (v > best) best = v, bj = j;
                }
                if (best > 0) out[i] = layerCol(l, bj * 16384 + pr * 20000, best);
            }
            break;
        }
        case kMixPulse: {
            const float s = powf(0.5f - 0.5f * cosf(wrap(T * 0.5, 1) * kTau), 1 + l.size / 20.0f);
            const float lo = l.amount / 100.0f;
            const Rgb c = layerCol(l, wrap(T * 2000, 65536), lo + (1 - lo) * s);
            for (int i = 0; i < LED_COUNT; i++) out[i] = c;
            break;
        }
        case kMixSpiral: {
            const int arms = 1 + l.amount / 25;
            const float k = 0.0008f + l.size * 0.00003f, ph = wrap(T * 2, kTau);
            for (int i = 0; i < LED_COUNT; i++) {
                const float x = gPx[i] - W / 2, y = (gPy[i] - H / 2) * 2;
                const float r = sqrtf(x * x + y * y), w = atan2f(y, x) * arms + r * k - ph;
                const float arm = 0.5f + 0.5f * sinf(w);
                out[i] = layerCol(l, w * 65536 / kTau / arms + r * 3, arm * arm);
            }
            break;
        }
        case kMixDots: {
            const int n = 1 + l.amount / 15;
            const float r = 180.0f + l.size * 4;
            for (int k = 0; k < n; k++) {
                const float bx = tri(T * 0.11 * (1 + hash8(k, 1) / 255.0) + hash8(k, 2) / 255.0) * W;
                const float by = tri(T * 0.37 * (1 + hash8(k, 3) / 255.0) + hash8(k, 4) / 255.0) * H;
                for (int i = 0; i < LED_COUNT; i++) {
                    const float d2 = (gPx[i] - bx) * (gPx[i] - bx) + (gPy[i] - by) * (gPy[i] - by);
                    if (d2 >= r * r) continue;
                    const Rgb s = layerCol(l, k * 65536.0f / n, 1 - d2 / (r * r));
                    out[i] = Rgb{max8(out[i].r, s.r), max8(out[i].g, s.g), max8(out[i].b, s.b)};
                }
            }
            break;
        }
        default: break;
    }
}

// --- the owner's painted animations ------------------------------------------------------

static const Paint* gPaints[kPaintSlots];

void engineSetPaint(int slot, const Paint* paint) {
    if (slot >= 0 && slot < kPaintSlots) gPaints[slot] = paint;
}

static Rgb paintBall(const Paint& p, int frame, int i) {
    const uint8_t k = p.px[frame][i / 2] >> (i % 2 * 4) & 15;
    return rgb(p.colours[k][0], p.colours[k][1], p.colours[k][2]);
}

// The frames in a loop, stepping or fading from one into the next.
static void drawPaint(int slot, const Ctx& c, Rgb* fb) {
    const Paint* p = gPaints[slot];
    if (!p) {
        memset(fb, 0, sizeof(Rgb) * LED_COUNT);
        return;
    }
    const uint32_t step = c.in.ms / p->frameMs;
    const int f = step % p->frames, next = (f + 1) % p->frames;
    const uint8_t t = p->fade && p->frames > 1 ? uint8_t(c.in.ms % p->frameMs * 255 / p->frameMs) : 0;
    for (int i = 0; i < LED_COUNT; i++) {
        const Rgb a = paintBall(*p, f, i);
        fb[i] = scale(t ? blend(a, paintBall(*p, next, i), t) : a, c.look.backBright);
    }
}

static void drawMix(int slot, const Ctx& c, Rgb* fb) {
    memset(fb, 0, sizeof(Rgb) * LED_COUNT);
    const Mix* m = gMixes[slot];
    if (!m) return;
    static Rgb layer[LED_COUNT];
    for (const MixLayer& l : m->layer) {
        if (l.kind == kMixOff || l.kind >= kMixKindCount || l.blend & kLayerHidden) continue;
        drawLayer(l, c.in.ms, layer);
        for (int i = 0; i < LED_COUNT; i++) {
            const Rgb s = layer[i];
            const uint8_t top = max8(s.r, max8(s.g, s.b));
            switch (l.blend) {
                case kBlendLighten: fb[i] = Rgb{max8(fb[i].r, s.r), max8(fb[i].g, s.g), max8(fb[i].b, s.b)}; break;
                case kBlendOver: fb[i] = add(scale(fb[i], 255 - top), s); break;  // covers by its own brightness
                case kBlendMask: fb[i] = scale(fb[i], top); break;  // lets the layers below through where it is lit
                default: fb[i] = add(fb[i], s); break;
            }
        }
    }
    for (int i = 0; i < LED_COUNT; i++) fb[i] = scale(fb[i], c.look.backBright);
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
        case kBackHeart: heart(fb, c); break;
        case kBackFireflies: fireflies(fb, c); break;
        case kBackSwirl: swirl(fb, c); break;
        case kBackSnake: snake(fb, c); break;
        case kBackBounce: bounce(fb, c); break;
        case kBackEqualizer: equalizer(fb, c); break;
        case kBackMood: mood(fb, c); break;
        case kBackCode: codeRain(fb, c); break;
        case kBackMeteors: meteors(fb, c); break;
        case kBackKaleido: kaleidoscope(fb, c); break;
        case kBackRadar: radar(fb, c); break;
        case kBackPendulum: pendulums(fb, c); break;
        case kBackBubbles: bubbles(fb, c); break;
        case kBackAurora: aurora(fb, c); break;
        case kBackWarp: warp(fb, c); break;
        case kBackDna: dna(fb, c); break;
        case kBackSolid: solid(fb, c); break;
        default:
            if (isMixBack(back)) drawMix(back - kBackMix, c, fb);
            else if (isPaintBack(back)) drawPaint(back - kBackPaint, c, fb);
            else memset(fb, 0, sizeof(Rgb) * LED_COUNT);
            break;
    }
}

// Fire, stars, rain, the snake, the bouncing balls and the bars build up
// from a dark field. When one of them comes
// on (or back after the night or a chime), a few seconds of it run at once,
// so it appears already going.
void drawBackground(uint8_t back, const Ctx& c, Rgb* fb) {
    static uint8_t lastBack = 255;
    static uint32_t lastMs = 0;
    const bool fresh = back != lastBack || c.in.ms - lastMs > 1000;
    lastBack = back;
    lastMs = c.in.ms;
    if (fresh && (back == kBackFire || back == kBackStars || back == kBackRain || back == kBackWeather ||
                  back == kBackSnake || back == kBackBounce || back == kBackEqualizer)) {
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
