// Colour and integer maths for the effects. No Arduino dependencies, so the
// renderer also builds on a desktop for the simulator (firmware/clock/sim).
#pragma once
#include <stdint.h>

struct Rgb {
    uint8_t r, g, b;
};

inline Rgb rgb(uint32_t c) { return Rgb{uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c)}; }
inline Rgb rgb(uint8_t r, uint8_t g, uint8_t b) { return Rgb{r, g, b}; }

inline uint8_t scale8(uint8_t v, uint8_t k) { return (uint16_t(v) * (uint16_t(k) + 1)) >> 8; }
inline Rgb scale(Rgb c, uint8_t k) { return Rgb{scale8(c.r, k), scale8(c.g, k), scale8(c.b, k)}; }
inline uint8_t qadd8(uint8_t a, uint8_t b) { return a + b > 255 ? 255 : a + b; }
inline uint8_t qsub8(uint8_t a, uint8_t b) { return a > b ? a - b : 0; }
inline Rgb add(Rgb a, Rgb b) { return Rgb{qadd8(a.r, b.r), qadd8(a.g, b.g), qadd8(a.b, b.b)}; }
inline uint8_t max8(uint8_t a, uint8_t b) { return a > b ? a : b; }

// amount 0 = a, 255 = b
inline Rgb blend(Rgb a, Rgb b, uint8_t amount) {
    auto mix = [amount](uint8_t x, uint8_t y) {
        return uint8_t(x + ((int(y) - int(x)) * (int(amount) + 1) >> 8));
    };
    return Rgb{mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b)};
}

Rgb hsv8(uint8_t h, uint8_t s, uint8_t v);

// Palette colour for a 16-bit index with linear blending; the end wraps to
// the start, as ColorFromPalette16 in AlexGyver/BallClock.
Rgb palette(uint8_t pal, uint16_t idx, uint8_t bright = 255);
// An own palette's 16 colours for palette kPalBuiltIn + k, or null to drop it.
void engineSetPalette(int k, const uint8_t (*colours)[3]);

// sin of a 16-bit angle (65536 = full turn), -32767..32767 (FastLED sin16).
int16_t sin16(uint16_t theta);
inline int16_t cos16(uint16_t theta) { return sin16(theta + 16384); }

uint16_t isqrt32(uint32_t v);

// 3D Perlin noise. Coordinates in 16.16 fixed point (65536 = one lattice
// cell), result 0..65535 centred at 32768, as inoise16 in FastLED.
uint16_t noise16(uint32_t x, uint32_t y, uint32_t z);

// Small fast PRNG.
uint32_t rand32();
inline uint8_t rand8() { return rand32() >> 24; }
inline uint16_t randRange(uint16_t lo, uint16_t hi) {  // [lo, hi)
    return hi > lo ? lo + rand32() % (hi - lo) : lo;
}
void seedRandom(uint32_t seed);

// Hash of a few small integers, for per-ball pseudo-random but stable values.
inline uint8_t hash8(uint32_t a, uint32_t b = 0) {
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
    h ^= h >> 15;
    h *= 0xC2B2AE3Du;
    return h >> 24;
}

// 0..65535 -> 0..65535, smooth start and end
inline uint16_t ease16(uint16_t t) {
    uint32_t t2 = (uint32_t(t) * t) >> 16;
    return (t2 * ((196608u - 2u * t) >> 2)) >> 14;
}
