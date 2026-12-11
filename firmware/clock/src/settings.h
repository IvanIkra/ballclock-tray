// Settings kept in flash. The look (background, digits, transition) is a
// separate struct, so the same values make up the saved scenes.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "layout.h"

enum Back : uint8_t {
    kBackNone,
    kBackGradient,   // AlexGyver: palette gradient at an angle
    kBackNoise,      // AlexGyver: Perlin noise through a palette
    kBackFire,       // flames rising from the bottom row
    kBackPlasma,     // sum of sine waves
    kBackRipples,    // drops making rings
    kBackStars,      // balls light up and fade one by one
    kBackRain,       // drops running down the strip
    kBackLava,       // slow merging blobs
    kBackSky,        // sky colour by the real sun position
    kBackLife,       // Game of Life on the hexagonal grid
    kBackHourglass,  // sand fills the clock over the hour
    kBackWeather,    // sky, clouds, rain, snow or storm from the forecast
    kBackHeart,      // a beating heart sending out rings
    kBackFireflies,  // soft lights drifting and blinking
    kBackSwirl,      // spiral arms turning around the middle
    kBackSnake,      // a snake hunting for food on the balls
    kBackBounce,     // balls bouncing off the edges, with trails
    kBackEqualizer,  // bars jumping as to music
    kBackMood,       // the whole clock in one slowly changing colour
    kBackCode,       // columns of falling code with bright heads
    kBackMeteors,    // shooting stars crossing the clock
    kBackKaleido,    // a kaleidoscope: waves folded into six mirrored slices
    kBackRadar,      // a sweeping beam that lights up blips
    kBackPendulum,   // a row of pendulums drifting in and out of step
    kBackBubbles,    // bubbles rising and wobbling
    kBackAurora,     // northern lights: curtains of colour waving at the top
    kBackWarp,       // stars rushing out from the middle
    kBackDna,        // two strands twisting round each other
    kBackSolid,      // one colour: hue from angle, saturation from scale
    kBackCount
};

// kStyleHidden shows the background alone: an animation without the time.
enum DigitStyle : uint8_t { kStyleSolid, kStylePalette, kStyleRainbow, kStyleInverse, kStyleGlow, kStyleHidden, kStyleCount };

enum Transition : uint8_t { kTransNone, kTransFade, kTransRoll, kTransFall, kTransDissolve, kTransRandom, kTransCount };

enum Chime : uint8_t { kChimeOff, kChimeWave, kChimeFireworks, kChimeRandom, kChimeCount };

enum NightSource : uint8_t { kNightOff, kNightSchedule, kNightLight, kNightCount };

static const char* const kBackNames[kBackCount] = {
    "None", "Gradient", "Noise", "Fire", "Plasma", "Ripples", "Stars",
    "Rain", "Lava lamp", "Sky", "Life", "Hourglass", "Weather", "Heart",
    "Fireflies", "Swirl", "Snake", "Bounce", "Equalizer", "Mood light", "Code rain",
    "Meteors", "Kaleidoscope", "Radar", "Pendulums", "Bubbles", "Aurora", "Warp", "DNA", "Solid colour",
};
static const char* const kStyleNames[kStyleCount] = {"Solid", "Palette", "Rainbow", "Inverse", "Glow", "None"};
static const char* const kTransNames[kTransCount] = {"None", "Fade", "Roll", "Fall", "Dissolve", "Random"};
static const char* const kChimeNames[kChimeCount] = {"Off", "Wave", "Fireworks", "Random"};
static const char* const kNightNames[kNightCount] = {"Off", "Schedule", "Light sensor"};

static constexpr int kSceneCount = 12;

// --- the owner's own animations ---------------------------------------------------
// Kept in files of their own (LittleFS), not in Settings, so they leave the
// settings layout as it was. A look shows one by its `back`: kBackMix + slot
// for a layered one, kBackPaint + slot for a painted one.
static constexpr uint8_t kBackMix = 100;
static constexpr int kMixSlots = 4;
static constexpr uint8_t kBackPaint = 110;
static constexpr int kPaintSlots = 4;
inline bool isMixBack(uint8_t b) { return b >= kBackMix && b < kBackMix + kMixSlots; }
inline bool isPaintBack(uint8_t b) { return b >= kBackPaint && b < kBackPaint + kPaintSlots; }

// A layered animation: up to three layers drawn bottom to top, each a kind of
// motion in a palette, mixed onto the ones below.
enum MixKind : uint8_t {
    kMixOff, kMixWash, kMixGradient, kMixWaves, kMixClouds, kMixSparkles, kMixComets,
    kMixRings, kMixOrbits, kMixRain, kMixScanner, kMixPulse, kMixSpiral, kMixDots, kMixKindCount
};
enum MixBlend : uint8_t { kBlendAdd, kBlendLighten, kBlendOver, kBlendMask, kBlendCount };
static const char* const kMixKindNames[kMixKindCount] = {
    "Off", "Colour wash", "Gradient", "Waves", "Clouds", "Sparkles", "Comets",
    "Rings", "Orbits", "Rain", "Scanner", "Pulse", "Spiral", "Bouncing dots",
};
static const char* const kBlendNames[kBlendCount] = {"Add", "Lighten", "Over", "Mask"};

// Palettes: 31 built in (palettes.h), then the owner's own, kept in files.
static constexpr int kPalBuiltIn = 31;
static constexpr int kUserPals = 4;
static constexpr int kPalTotal = kPalBuiltIn + kUserPals;
static constexpr int kPalStops = 6;
// An own palette: the colours the owner picked, and the 16 the clock uses,
// worked out from them on the page.
struct UserPal {
    char name[16];      // UTF-8, zero-padded
    uint8_t stops;      // 2..kPalStops
    uint8_t stripes;    // 1: each colour a band of its own; 0: smooth, round to the first
    uint8_t stop[kPalStops][3];
    uint8_t colours[16][3];
};
static_assert(sizeof(UserPal) == 84, "the page sends a UserPal as 84 bytes");

inline void sanitizeUserPal(UserPal& u) {
    u.name[sizeof(u.name) - 1] = 0;
    if (u.stops < 2) u.stops = 2;
    if (u.stops > kPalStops) u.stops = kPalStops;
    u.stripes = u.stripes ? 1 : 0;
}

static constexpr int kMixLayers = 3;
static constexpr uint8_t kLayerHidden = 0x80;  // in MixLayer::blend: kept, but not drawn
struct MixLayer {
    uint8_t kind, pal, bright, speed, size, amount, angle, blend;  // speed, size, amount 0..100
};
struct Mix {
    char name[32];  // UTF-8, zero-padded
    MixLayer layer[kMixLayers];
};
static_assert(sizeof(Mix) == 56, "the page sends a Mix as 56 bytes");

// A painted animation: frames drawn ball by ball on the page, played in a
// loop. Each ball is a 4-bit index into the painting's 16 colours; colour 0 is
// dark.
static constexpr int kPaintFrames = 32;
struct Paint {
    char name[32];      // UTF-8, zero-padded
    uint8_t frames;     // 1..kPaintFrames
    uint8_t fade;       // 1: each frame fades into the next
    uint16_t frameMs;   // how long a frame shows, 40..5000 (little-endian)
    uint8_t colours[16][3];
    uint8_t px[kPaintFrames][LED_COUNT / 2];  // two balls a byte, the even one in the low half
};
static_assert(sizeof(Paint) == 2132, "the page sends a Paint as 2132 bytes");

inline void sanitizePaint(Paint& p) {
    p.name[sizeof(p.name) - 1] = 0;
    if (p.frames < 1) p.frames = 1;
    if (p.frames > kPaintFrames) p.frames = kPaintFrames;
    p.fade = p.fade ? 1 : 0;
    if (p.frameMs < 40) p.frameMs = 40;
    if (p.frameMs > 5000) p.frameMs = 5000;
    p.colours[0][0] = p.colours[0][1] = p.colours[0][2] = 0;
}

inline void sanitizeMix(Mix& m) {
    m.name[sizeof(m.name) - 1] = 0;
    for (auto& l : m.layer) {
        if (l.kind >= kMixKindCount) l.kind = kMixOff;
        if (l.pal >= kPalTotal) l.pal = 0;
        if (l.speed > 100) l.speed = 100;
        if (l.size > 100) l.size = 100;
        if (l.amount > 100) l.amount = 100;
        const uint8_t hidden = l.blend & kLayerHidden;
        l.blend &= ~kLayerHidden;
        if (l.blend >= kBlendCount) l.blend = kBlendAdd;
        l.blend |= hidden;
    }
}

struct Look {
    uint8_t back;
    uint8_t pal;
    uint8_t backBright;  // 0..255
    uint8_t speed;       // 0..100
    uint8_t scale;       // 0..100
    uint8_t angle;       // gradient direction, 256 = full turn
    uint8_t font;
    uint8_t style;
    uint8_t trans;
    uint8_t r, g, b;     // digit colour
};

struct Settings {
    uint32_t magic;
    Look look;
    Look scenes[kSceneCount];
    uint16_t sceneMask;  // bit i: scene i is saved
    uint16_t playlist;   // minutes between scenes, 0 = off
    uint8_t ring;        // seconds dot around the edge
    uint8_t chime;       // hourly animation
    uint8_t tempEvery;   // show the temperature every N minutes, 0 = off
    uint8_t weatherOn;   // fetch the forecast
    uint8_t bright;      // manual brightness, 1..255
    uint8_t autoBright;  // follow the light sensor
    uint8_t brightMin;   // auto brightness range
    uint8_t brightMax;
    uint8_t nightSrc;    // NightSource
    uint8_t nightFrom;   // hour, local time
    uint8_t nightTo;
    uint8_t nightBright;
    uint8_t nightLight;  // light sensor threshold / 4
    uint8_t nr, ng, nb;  // night digit colour
    uint8_t contrast;    // how much the background gives way to the digits, 0 = not at all
    uint16_t maxMilliamps;
    float lat, lon;      // for the sun and the forecast
    char tz[40];         // POSIX TZ string
    char place[48];      // town name shown on the page, UTF-8
    // Added after the layout above was in use: older flash images hold 0 or
    // 0xFF here, so timeExt says whether the fields after it are set.
    uint8_t timeExt;     // kTimeExt once they are
    uint8_t leadZero;    // 07:30 instead of 7:30
    uint8_t colonBlink;  // 0: the colon stays lit
};

static constexpr uint32_t kSettingsMagic = 0xBC1C0007;
static constexpr uint8_t kTimeExt = 0x5A;

// The fields after Settings::timeExt as the clock comes with them.
inline void defaultTimeExt(Settings& s) {
    s.timeExt = kTimeExt;
    s.leadZero = 0;
    s.colonBlink = 1;
}

inline Look defaultLook() {
    Look l{};
    l.back = kBackNone;
    l.pal = 0;
    l.backBright = 160;
    l.speed = 50;
    l.scale = 50;
    l.angle = 0;
    l.font = 1;  // slanted 3x5, as before
    l.style = kStyleSolid;
    l.trans = kTransFade;
    l.r = 255;
    l.g = 190;
    l.b = 120;
    return l;
}

inline Look makeLook(uint8_t back, uint8_t pal, uint8_t backBright, uint8_t speed, uint8_t scale, uint8_t font,
                     uint8_t style, uint8_t trans, uint32_t ink) {
    Look l = defaultLook();
    l.back = back;
    l.pal = pal;
    l.backBright = backBright;
    l.speed = speed;
    l.scale = scale;
    l.font = font;
    l.style = style;
    l.trans = trans;
    l.r = ink >> 16;
    l.g = ink >> 8;
    l.b = ink;
    return l;
}

// Scenes the clock comes with, so the button steps through finished looks
// from the first day: six with the time, then four animations without it.
// The last slots stay free for the owner's own.
static constexpr int kFactoryScenes = 10;
inline Look factoryScene(int i) {
    switch (i) {
        case 1: return makeLook(kBackFire, 1, 110, 50, 45, 1, kStyleSolid, kTransFall, 0xfff0d8);
        case 2: return makeLook(kBackNoise, 30, 130, 25, 35, 1, kStyleGlow, kTransRoll, 0xffffff);
        case 3: return makeLook(kBackSky, 0, 150, 50, 50, 1, kStyleSolid, kTransFade, 0xffffff);
        case 4: return makeLook(kBackGradient, 10, 255, 20, 30, 1, kStyleInverse, kTransDissolve, 0xffffff);
        case 5: return makeLook(kBackLava, 15, 150, 40, 75, 2, kStyleSolid, kTransFade, 0xfff4e0);
        case 6: return makeLook(kBackHeart, 21, 255, 50, 50, 1, kStyleHidden, kTransFade, 0xffffff);
        case 7: return makeLook(kBackFireflies, 6, 255, 40, 50, 1, kStyleHidden, kTransFade, 0xffffff);
        case 8: return makeLook(kBackSwirl, 9, 200, 40, 50, 1, kStyleHidden, kTransFade, 0xffffff);
        case 9: return makeLook(kBackSnake, 10, 255, 50, 50, 1, kStyleHidden, kTransFade, 0xffffff);
        default: return defaultLook();
    }
}

inline void defaultSettings(Settings& s) {
    memset(&s, 0, sizeof(s));
    s.magic = kSettingsMagic;
    s.look = defaultLook();
    for (int i = 0; i < kSceneCount; i++) s.scenes[i] = factoryScene(i);
    s.sceneMask = (1 << kFactoryScenes) - 1;
    s.ring = 0;
    s.chime = kChimeWave;
    s.tempEvery = 0;
    s.weatherOn = 0;
    s.bright = 120;
    s.autoBright = 1;
    s.brightMin = 8;
    s.brightMax = 200;
    s.nightSrc = kNightSchedule;
    s.nightFrom = 23;
    s.nightTo = 7;
    s.nightBright = 6;
    s.nightLight = 12;
    s.nr = 255;
    s.ng = 20;
    s.nb = 0;
    s.contrast = 220;
    s.maxMilliamps = 2500;
    s.lat = 55.75f;  // Moscow
    s.lon = 37.62f;
    strncpy(s.tz, "MSK-3", sizeof(s.tz) - 1);  // UTC+3, no DST
    strncpy(s.place, "Moscow", sizeof(s.place) - 1);
    defaultTimeExt(s);
}

// Fixes values that could come from an older or damaged flash image.
inline void sanitizeLook(Look& l) {
    if (l.back >= kBackCount && !isMixBack(l.back) && !isPaintBack(l.back)) l.back = kBackNone;
    if (l.pal >= kPalTotal) l.pal = 0;
    if (l.speed > 100) l.speed = 100;
    if (l.scale > 100) l.scale = 100;
    if (l.font >= 3) l.font = 0;
    if (l.style >= kStyleCount) l.style = kStyleSolid;
    if (l.trans >= kTransCount) l.trans = kTransNone;
}

// Settings of one or two bytes that the web page reads and writes by name.
struct Field {
    const char* name;
    uint16_t offset;
    uint8_t size;
    uint16_t lo, hi;
};

#define SF(name, member, lo, hi) {name, offsetof(Settings, member), sizeof(Settings::member), lo, hi}
static const Field kFields[] = {
    SF("back", look.back, 0, 113),  // up to kBackPaint + kPaintSlots - 1; sanitizeLook drops the gaps
    SF("pal", look.pal, 0, kPalTotal - 1),
    SF("backBright", look.backBright, 0, 255),
    SF("speed", look.speed, 0, 100),
    SF("scale", look.scale, 0, 100),
    SF("angle", look.angle, 0, 255),
    SF("font", look.font, 0, 2),
    SF("style", look.style, 0, kStyleCount - 1),
    SF("trans", look.trans, 0, kTransCount - 1),
    SF("r", look.r, 0, 255),
    SF("g", look.g, 0, 255),
    SF("b", look.b, 0, 255),
    SF("playlist", playlist, 0, 1440),
    SF("ring", ring, 0, 1),
    SF("chime", chime, 0, kChimeCount - 1),
    SF("tempEvery", tempEvery, 0, 60),
    SF("weatherOn", weatherOn, 0, 1),
    SF("bright", bright, 1, 255),
    SF("autoBright", autoBright, 0, 1),
    SF("brightMin", brightMin, 1, 255),
    SF("brightMax", brightMax, 1, 255),
    SF("nightSrc", nightSrc, 0, kNightCount - 1),
    SF("nightFrom", nightFrom, 0, 23),
    SF("nightTo", nightTo, 0, 23),
    SF("nightBright", nightBright, 1, 255),
    SF("nightLight", nightLight, 0, 255),
    SF("nr", nr, 0, 255),
    SF("ng", ng, 0, 255),
    SF("nb", nb, 0, 255),
    SF("contrast", contrast, 0, 255),
    SF("leadZero", leadZero, 0, 1),
    SF("colonBlink", colonBlink, 0, 1),
};
#undef SF
static constexpr int kFieldCount = sizeof(kFields) / sizeof(kFields[0]);

inline uint16_t fieldGet(const Settings& s, const Field& f) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(&s) + f.offset;
    if (f.size == 1) return *p;
    uint16_t v;
    memcpy(&v, p, 2);
    return v;
}
inline void fieldSet(Settings& s, const Field& f, long v) {
    const uint16_t c = v < f.lo ? f.lo : v > f.hi ? f.hi : uint16_t(v);
    uint8_t* p = reinterpret_cast<uint8_t*>(&s) + f.offset;
    if (f.size == 1) *p = uint8_t(c);
    else memcpy(p, &c, 2);
}
