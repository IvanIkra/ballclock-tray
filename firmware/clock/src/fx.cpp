#include "fx.h"

#include "palettes.h"
#include "settings.h"

static_assert(kPalBuiltIn == PALETTE_COUNT, "settings.h counts the built-in palettes");

// The owner's palettes: their 16 colours, or null for a free place.
static const uint8_t (*gUserPals[kUserPals])[3];

void engineSetPalette(int k, const uint8_t (*colours)[3]) {
    if (k >= 0 && k < kUserPals) gUserPals[k] = colours;
}

Rgb hsv8(uint8_t h, uint8_t s, uint8_t v) {
    const uint8_t region = h / 43;
    const uint8_t rem = (h - region * 43) * 6;
    const uint8_t p = (v * (255 - s)) >> 8;
    const uint8_t q = (v * (255 - ((s * rem) >> 8))) >> 8;
    const uint8_t t = (v * (255 - ((s * (255 - rem)) >> 8))) >> 8;
    switch (region) {
        case 0: return Rgb{v, t, p};
        case 1: return Rgb{q, v, p};
        case 2: return Rgb{p, v, t};
        case 3: return Rgb{p, q, v};
        case 4: return Rgb{t, p, v};
        default: return Rgb{v, p, q};
    }
}

Rgb palette(uint8_t pal, uint16_t idx, uint8_t bright) {
    const uint8_t i = idx >> 12, j = (i + 1) & 15;
    const uint8_t frac = idx >> 4;
    Rgb c, next;
    const uint8_t(*own)[3] = pal >= kPalBuiltIn && pal < kPalTotal ? gUserPals[pal - kPalBuiltIn] : nullptr;
    if (own) {
        c = Rgb{own[i][0], own[i][1], own[i][2]};
        next = Rgb{own[j][0], own[j][1], own[j][2]};
    } else {
        const uint32_t* p = kPalettes[pal < PALETTE_COUNT ? pal : 0];  // a deleted own one: the first
        c = rgb(p[i]);
        next = rgb(p[j]);
    }
    if (frac) c = blend(c, next, frac);
    return bright == 255 ? c : scale(c, bright);
}

int16_t sin16(uint16_t theta) {
    static const uint16_t base[] = {0, 6393, 12539, 18204, 23170, 27245, 30273, 32137};
    static const uint8_t slope[] = {49, 48, 44, 38, 31, 23, 14, 4};
    uint16_t offset = (theta & 0x3FFF) >> 3;  // 0..2047
    if (theta & 0x4000) offset = 2047 - offset;
    const uint8_t section = offset / 256;
    const uint8_t secoffset8 = uint8_t(offset) / 2;
    int16_t y = slope[section] * secoffset8 + base[section];
    return (theta & 0x8000) ? -y : y;
}

uint16_t isqrt32(uint32_t v) {
    uint32_t res = 0, bit = 1UL << 30;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= res + bit) {
            v -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return res;
}

// --- random --------------------------------------------------------------------

static uint32_t rngState = 0x12345678;

void seedRandom(uint32_t seed) { rngState = seed ? seed : 0x12345678; }

uint32_t rand32() {
    uint32_t x = rngState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return rngState = x;
}

// --- Perlin noise ----------------------------------------------------------------

static uint8_t perm[256];
static bool permReady = false;

static void initPerm() {
    uint32_t s = 0xBA11C10C;
    for (int i = 0; i < 256; i++) perm[i] = i;
    for (int i = 255; i > 0; i--) {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        const int j = s % (i + 1);
        const uint8_t t = perm[i];
        perm[i] = perm[j];
        perm[j] = t;
    }
    permReady = true;
}

static inline uint8_t P(int i) { return perm[i & 255]; }

// gradient dot product, x, y, z in -65536..65536, result about -32768..32768
static inline int32_t grad(uint8_t h, int32_t x, int32_t y, int32_t z) {
    h &= 15;
    const int32_t u = h < 8 ? x : y;
    const int32_t v = h < 4 ? y : (h == 12 || h == 14 ? x : z);
    return (((h & 1) ? -u : u) + ((h & 2) ? -v : v)) >> 2;
}

static inline int32_t lerp(int32_t a, int32_t b, uint16_t f) {
    return a + int32_t((int64_t(b - a) * f) >> 16);
}

static inline uint16_t fade(uint16_t t) { return ease16(t); }

uint16_t noise16(uint32_t x, uint32_t y, uint32_t z) {
    if (!permReady) initPerm();
    const uint8_t X = x >> 16, Y = y >> 16, Z = z >> 16;
    const int32_t fx = x & 0xFFFF, fy = y & 0xFFFF, fz = z & 0xFFFF;
    const uint16_t u = fade(fx), v = fade(fy), w = fade(fz);

    const uint8_t A = P(X) + Y, AA = P(A) + Z, AB = P(A + 1) + Z;
    const uint8_t B = P(X + 1) + Y, BA = P(B) + Z, BB = P(B + 1) + Z;
    const int32_t gx = fx - 65536, gy = fy - 65536, gz = fz - 65536;

    const int32_t n = lerp(lerp(lerp(grad(P(AA), fx, fy, fz), grad(P(BA), gx, fy, fz), u),
                                lerp(grad(P(AB), fx, gy, fz), grad(P(BB), gx, gy, fz), u), v),
                           lerp(lerp(grad(P(AA + 1), fx, fy, gz), grad(P(BA + 1), gx, fy, gz), u),
                                lerp(grad(P(AB + 1), fx, gy, gz), grad(P(BB + 1), gx, gy, gz), u), v),
                           w);
    // n is mostly within +-16000; stretch it over the full range
    int32_t r = 32768 + n * 2;
    if (r < 0) r = 0;
    if (r > 65535) r = 65535;
    return r;
}
