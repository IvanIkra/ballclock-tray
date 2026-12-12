// Frame renderer: backgrounds, digits, transitions and events. It has no
// Arduino dependencies; main.cpp feeds it the time and sensor values.
#pragma once
#include <stdint.h>
#include <time.h>

#include "fx.h"
#include "layout.h"
#include "settings.h"

struct Weather {
    bool valid;
    float temp;    // deg C
    uint8_t code;  // WMO weather code (open-meteo)
};

struct FrameInput {
    uint32_t ms;       // millis()
    bool timeValid;
    bool noNetwork;    // not on Wi-Fi: with no time either, "open the app"
    int hour, minute, second;
    uint16_t milli;    // within the second
    time_t utc;        // for the sun position
    uint16_t light;    // light sensor, 0..1023
    Weather weather;
};

// --- grid (grid.cpp) -------------------------------------------------------------

// Hexagonal grid: kXY in layout.h, half-pitch columns gx 0..38, rows 0..6 top-down.
// Neighbour directions: E, NE, NW, W, SW, SE.
enum { kE, kNE, kNW, kW, kSW, kSE };
static constexpr uint8_t kNone = 255;
static constexpr int kPitch = 256;    // ball pitch in position units
static constexpr int kRowPitch = 222; // row pitch, sqrt(3)/2 of the ball pitch

extern uint8_t gGx[LED_COUNT], gRow[LED_COUNT];
extern int16_t gPx[LED_COUNT], gPy[LED_COUNT];  // position, y down
extern uint8_t gNb[LED_COUNT][6];
extern uint8_t gRing[LED_COUNT];  // edge balls clockwise from the top middle
extern uint8_t gRingLen;
extern uint8_t gSand[LED_COUNT];  // bottom-up, centre-out fill order

void gridBegin();
int ledAt(int gx, int row);       // -1 if no ball
int ledDiag(int x, int y);        // -1 if no ball

// --- backgrounds (backgrounds.cpp) ---------------------------------------------

struct Ctx {
    const Look& look;
    const FrameInput& in;
    const Settings& cfg;
    uint32_t count;  // time scaled by the speed, as in AlexGyver/BallClock
};

void drawBackground(uint8_t back, const Ctx& c, Rgb* fb);
// The owner's layered animations (settings.h): kBackMix + slot shows one;
// nullptr empties the slot (it draws dark). The pointer is kept, so the Mix
// must stay where it is.
void engineSetMix(int slot, const Mix* mix);
// The same for the painted ones, kBackPaint + slot.
void engineSetPaint(int slot, const Paint* paint);
void drawChime(uint8_t kind, uint32_t elapsed, Rgb* fb);
void drawStarsOver(Rgb* fb, uint8_t density, uint8_t bright);  // night sky stars
float sunElevation(time_t utc, float lat, float lon, float* hourAngle);

// --- renderer (face.cpp) -----------------------------------------------------------

void engineBegin(uint32_t seed);
// Renders one frame into fb and returns the brightness to show it with.
// A change of look, the night mode, a chime or the scrolling address blends
// in over 0.6 s; the brightness glides.
uint8_t engineRender(const Settings& cfg, const FrameInput& in, Rgb* fb);
void engineChimeNow(uint32_t ms);
// Plays the minute change of the current look once more, from the minute before.
void engineTransNow();
// Scrolls a line of digits, dots and dashes (an IP address) twice over a dark
// clock, in place of everything else; an empty string or engineHideText()
// stops it.
void engineShowText(const char* text, uint32_t ms);
void engineHideText();
bool engineTextOn();
// Clears the frame and draws a short label (digits, '.', '-', A B I P R S T) in
// the middle.
void engineDrawLabel(Rgb* fb, const char* text, Rgb colour);
// Button hold: a dark clock with a ring of edge balls filling clockwise from
// the top middle up to `progress` (0..65535) and a label saying what letting
// go does: "IP" in blue (the address scrolls), or "AP" (the backup access
// point) when the clock is not on Wi-Fi, until kHoldIpUntil, then "RST"
// in red. With `confirm` the label blinks and the ring shows the time left
// to start the second, confirming hold.
static constexpr uint16_t kHoldIpUntil = 39321;  // 60 % of the ring
void engineDrawHold(Rgb* fb, uint16_t progress, uint32_t ms, bool confirm = false, bool ap = false);
// The edge balls clockwise from the top middle up to `progress` (0..65535).
void engineDrawRing(Rgb* fb, uint16_t progress, Rgb colour);
// A firmware update coming in: a dark clock, a green ring and the percent.
void engineDrawUpdate(Rgb* fb, uint16_t progress);
// The confirming hold: balls fill red from the bottom up to `progress`.
void engineDrawFill(Rgb* fb, uint16_t progress);
bool engineIsNight(const Settings& cfg, const FrameInput& in);
// The background ball `back` dimmed where it could be taken for a digit of
// colour `ink`, by `amount` 0..255 (Settings::contrast).
Rgb engineGiveWay(Rgb back, Rgb ink, uint8_t amount);
// Dots along the bottom row for a moment: `count` of them, `index` lit, after
// the button steps to another scene or background.
void engineShowIndex(uint8_t index, uint8_t count, uint32_t ms);
// The power-on intro at `t` ms (the renderer plays it on its own at boot).
void engineDrawIntro(Rgb* fb, uint32_t t);
