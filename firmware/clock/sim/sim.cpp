// Desktop simulator for the clock renderer: runs a scenario frame by frame
// and writes a contact sheet of a few frames as a PPM image.
//
//   make sim   ->  build/sim/<scenario>.png
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include <string>
#include <vector>

#include "../src/engine.h"

static constexpr int kScale = 8;  // position units per pixel
static constexpr int kMargin = 24;
static constexpr int kFrameW = 38 * kPitch / 2 / kScale + 2 * kMargin;
static constexpr int kFrameH = 6 * kRowPitch / kScale + 2 * kMargin;

struct Image {
    int w, h;
    std::vector<uint8_t> px;
    Image(int w, int h) : w(w), h(h), px(w * h * 3, 18) {}
    void dot(int cx, int cy, int r, Rgb c) {
        for (int y = cy - r; y <= cy + r; y++)
            for (int x = cx - r; x <= cx + r; x++) {
                if (x < 0 || y < 0 || x >= w || y >= h) continue;
                const int d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy);
                if (d2 > r * r) continue;
                uint8_t* p = &px[(y * w + x) * 3];
                p[0] = c.r;
                p[1] = c.g;
                p[2] = c.b;
            }
    }
    void save(const std::string& path) const {
        FILE* f = fopen(path.c_str(), "wb");
        if (!f) {
            perror(path.c_str());
            exit(1);
        }
        fprintf(f, "P6\n%d %d\n255\n", w, h);
        fwrite(px.data(), 1, px.size(), f);
        fclose(f);
    }
};

// Shows the frame the way the balls glow: brightness applied, then a gamma
// lift so dim colours stay visible on a monitor. `eye` instead shows the
// light as the eye takes it in a room (gamma 1 / 2.2) with some of it
// bleeding into the touching balls: that is where digits get lost.
static void drawFrame(Image& img, int row, const Rgb* fb, uint8_t bright, bool eye = false) {
    for (int i = 0; i < LED_COUNT; i++) {
        Rgb c = scale(fb[i], bright);
        if (eye) {
            float sum[3] = {0, 0, 0};
            int n = 0;
            for (int d = 0; d < 6; d++)
                if (gNb[i][d] != kNone) {
                    const Rgb o = scale(fb[gNb[i][d]], bright);
                    sum[0] += o.r, sum[1] += o.g, sum[2] += o.b, n++;
                }
            auto see = [&](uint8_t v, float s) {
                const float lin = (0.85f * v + 0.15f * (n ? s / n : 0)) / 255.0f;
                return uint8_t(255.0f * powf(lin, 1 / 2.2f) + 0.5f);
            };
            c = Rgb{see(c.r, sum[0]), see(c.g, sum[1]), see(c.b, sum[2])};
        } else {
            auto lift = [](uint8_t v) { return uint8_t(v ? 30 + v * 225 / 255 : 0); };
            c = Rgb{lift(c.r), lift(c.g), lift(c.b)};
        }
        const int x = kMargin + gPx[i] / kScale;
        const int y = row * kFrameH + kMargin + gPy[i] / kScale;
        img.dot(x, y, 15, Rgb{40, 40, 40});
        img.dot(x, y, 14, c.r || c.g || c.b ? c : Rgb{28, 28, 28});
    }
}

struct Scenario {
    std::string name;
    Look look;
    int hour, minute, second;  // start time
    std::vector<int> shots;    // ms from the start
    void (*tweak)(Settings&, FrameInput&);
    void (*step)(Settings&, FrameInput&, int t) = nullptr;  // every frame, t = ms from the start
    uint32_t ms0 = 1000000;  // millis() at the start; the intro plays only near 0
};

static void run(const Scenario& s, const std::string& outDir) {
    Settings cfg;
    defaultSettings(cfg);
    cfg.look = s.look;
    cfg.autoBright = 0;
    cfg.bright = 255;
    cfg.nightSrc = kNightOff;
    cfg.chime = kChimeOff;
    FrameInput in{};
    in.timeValid = true;
    in.light = 600;
    in.weather = Weather{true, -7.4f, 3};
    // 2026-06-21 local time = UTC+3
    const time_t day = 1782000000 - 1782000000 % 86400;
    if (s.tweak) s.tweak(cfg, in);

    Image img(kFrameW, kFrameH * int(s.shots.size()));
    static Rgb fb[LED_COUNT];
    const uint32_t ms0 = s.ms0;
    const int last = s.shots.back();
    size_t shot = 0;
    for (int t = 0; t <= last; t += 20) {
        const uint32_t total = (uint32_t(s.hour) * 3600 + s.minute * 60 + s.second) * 1000 + t;
        in.ms = ms0 + t;
        in.hour = total / 3600000 % 24;
        in.minute = total / 60000 % 60;
        in.second = total / 1000 % 60;
        in.milli = total % 1000;
        in.utc = day + total / 1000 - 3 * 3600;
        if (s.step) s.step(cfg, in, t);
        const uint8_t bright = engineRender(cfg, in, fb);
        while (shot < s.shots.size() && t >= s.shots[shot]) drawFrame(img, int(shot++), fb, bright);
    }
    img.save(outDir + "/" + s.name + ".ppm");
}

static Look look(uint8_t back, uint8_t pal, uint8_t style = kStyleSolid, uint8_t trans = kTransNone) {
    Look l = defaultLook();
    l.back = back;
    l.pal = pal;
    l.style = style;
    l.trans = trans;
    return l;
}

// Layered animations to try every layer kind and blend; slot 0 is swapped in
// by each mix_ scenario. Layer: kind, palette, brightness, speed, size, amount, direction, blend.
static Mix gSample[6] = {
    {"Sea", {{kMixWaves, 13, 200, 40, 60, 60, 0, kBlendAdd}, {kMixSparkles, 19, 255, 50, 40, 40, 0, kBlendLighten}, {}}},
    {"Drive", {{kMixClouds, 23, 120, 30, 50, 30, 0, kBlendAdd}, {kMixComets, 9, 255, 60, 40, 45, 0, kBlendAdd},
               {kMixRings, 10, 200, 50, 50, 30, 0, kBlendAdd}}},
    {"Scan", {{kMixGradient, 10, 255, 40, 30, 0, 0, kBlendAdd}, {kMixScanner, 0, 255, 50, 60, 50, 0, kBlendMask}, {}}},
    {"Disco", {{kMixSpiral, 9, 200, 50, 40, 50, 0, kBlendAdd}, {kMixOrbits, 11, 255, 50, 50, 60, 0, kBlendLighten},
               {kMixPulse, 19, 255, 40, 30, 30, 0, kBlendMask}}},
    {"Storm", {{kMixWash, 27, 90, 30, 0, 40, 0, kBlendAdd}, {kMixRain, 19, 255, 50, 50, 60, 0, kBlendOver}, {}}},
    {"Play", {{kMixDots, 10, 255, 50, 40, 60, 0, kBlendAdd}, {kMixComets, 25, 200, 40, 60, 20, 64, kBlendLighten}, {}}},
};

static void useSample(Settings& c, int k) {
    engineSetMix(0, &gSample[k]);
    c.look.back = kBackMix;
    c.look.style = kStyleHidden;
    c.look.backBright = 255;
}

// A painted animation: a lit column running across, red, then fading into blue.
static Paint gPaint;
static void usePaint(Settings& c) {
    memset(&gPaint, 0, sizeof(gPaint));
    gPaint.frames = 4;
    gPaint.fade = 1;
    gPaint.frameMs = 500;
    const uint8_t cols[3][3] = {{255, 40, 0}, {40, 90, 255}, {255, 255, 255}};
    memcpy(gPaint.colours[1], cols, sizeof(cols));
    for (int f = 0; f < 4; f++)
        for (int i = 0; i < LED_COUNT; i++) {
            const int k = gGx[i] / 10 == f ? 1 + (f % 2) : gRow[i] == 3 ? 3 : 0;
            gPaint.px[f][i / 2] |= k << (i % 2 * 4);
        }
    engineSetPaint(0, &gPaint);
    c.look.back = kBackPaint;
    c.look.style = kStyleHidden;
    c.look.backBright = 255;
}

int main(int argc, char** argv) {
    const std::string out = argc > 1 ? argv[1] : ".";
    engineBegin(42);
    const std::vector<int> slow = {0, 1500, 3000, 6000};
    const std::vector<int> trans = {59000, 59900, 60150, 60300, 60500, 60800, 61200, 62000};

    std::vector<Scenario> list = {
        {"back_none", look(kBackNone, 0), 12, 34, 0, {0, 400}, nullptr},
        {"back_gradient", look(kBackGradient, 23), 12, 34, 0, slow, nullptr},
        {"back_noise", look(kBackNoise, 30), 12, 34, 0, slow, nullptr},
        {"back_fire", look(kBackFire, 1), 12, 34, 0, slow, nullptr},
        {"back_plasma", look(kBackPlasma, 9), 12, 34, 0, slow, nullptr},
        {"back_ripples", look(kBackRipples, 10), 12, 34, 0, slow, nullptr},
        {"back_stars", look(kBackStars, 12), 12, 34, 0, slow, nullptr},
        {"back_rain", look(kBackRain, 7), 12, 34, 0, slow, nullptr},
        {"back_lava", look(kBackLava, 1, kStyleGlow), 12, 34, 0, slow, nullptr},
        {"back_sky_day", look(kBackSky, 0), 13, 0, 5, {0}, nullptr},
        {"back_sky_dusk", look(kBackSky, 0), 21, 15, 0, {0}, nullptr},
        {"back_sky_night", look(kBackSky, 0), 1, 15, 0, {0, 3000}, nullptr},
        {"back_life", look(kBackLife, 10), 12, 34, 0, {0, 3000, 6000, 12000}, nullptr},
        {"back_hourglass", look(kBackHourglass, 15), 12, 34, 0, {0, 500}, nullptr},
        {"back_weather_snow", look(kBackWeather, 0), 12, 34, 0, slow,
         [](Settings&, FrameInput& in) { in.weather.code = 73; }},
        {"back_heart", look(kBackHeart, 21, kStyleHidden), 12, 34, 0, {0, 80, 300, 900}, nullptr},
        {"back_fireflies", look(kBackFireflies, 6, kStyleHidden), 12, 34, 0, {0, 1500, 3000, 6000}, nullptr},
        {"back_swirl", look(kBackSwirl, 9, kStyleHidden), 12, 34, 0, slow, nullptr},
        {"back_snake", look(kBackSnake, 10, kStyleHidden), 12, 34, 0, {0, 3000, 9000, 20000}, nullptr},
        {"back_bounce", look(kBackBounce, 9, kStyleHidden), 12, 34, 0, {0, 300, 600, 3000}, nullptr},
        {"back_equalizer", look(kBackEqualizer, 0, kStyleHidden), 12, 34, 0, {0, 250, 500, 1500}, nullptr},
        {"back_mood", look(kBackMood, 30, kStyleHidden), 12, 34, 0, {0, 20000}, nullptr},
        {"back_code", look(kBackCode, 14, kStyleHidden), 12, 34, 0, {0, 400, 800, 1600}, nullptr},
        {"back_meteors", look(kBackMeteors, 9, kStyleHidden), 12, 34, 0, {0, 400, 800, 1600}, nullptr},
        {"back_kaleido", look(kBackKaleido, 10, kStyleHidden), 12, 34, 0, {0, 3000, 6000, 9000}, nullptr},
        {"back_radar", look(kBackRadar, 14, kStyleHidden), 12, 34, 0, {0, 400, 800, 1200}, nullptr},
        {"back_pendulum", look(kBackPendulum, 10, kStyleHidden), 12, 34, 0, {0, 4000, 8000, 16000}, nullptr},
        {"back_bubbles", look(kBackBubbles, 13, kStyleHidden), 12, 34, 0, {0, 800, 1600, 2400}, nullptr},
        {"back_aurora", look(kBackAurora, 30, kStyleHidden), 12, 34, 0, {0, 3000, 6000, 9000}, nullptr},
        {"back_warp", look(kBackWarp, 19, kStyleHidden), 12, 34, 0, {0, 300, 600, 900}, nullptr},
        {"back_dna", look(kBackDna, 9, kStyleHidden), 12, 34, 0, {0, 1000, 2000, 3000}, nullptr},
        {"back_solid", look(kBackSolid, 0), 12, 34, 0, {0}, [](Settings& c, FrameInput&) {
             c.look.angle = 150;  // blue
             c.look.scale = 70;
             c.look.backBright = 120;
         }},
        {"paint", look(kBackNone, 0), 12, 34, 0, {0, 240, 500, 1240}, [](Settings& c, FrameInput&) { usePaint(c); }},
        {"mix_sea", look(kBackNone, 0), 12, 34, 0, {0, 700, 1400, 2800}, [](Settings& c, FrameInput&) { useSample(c, 0); }},
        {"mix_drive", look(kBackNone, 0), 12, 34, 0, {0, 700, 1400, 2800}, [](Settings& c, FrameInput&) { useSample(c, 1); }},
        {"mix_scan", look(kBackNone, 0), 12, 34, 0, {0, 700, 1400, 2800}, [](Settings& c, FrameInput&) { useSample(c, 2); }},
        {"mix_disco", look(kBackNone, 0), 12, 34, 0, {0, 700, 1400, 2800}, [](Settings& c, FrameInput&) { useSample(c, 3); }},
        {"mix_storm", look(kBackNone, 0), 12, 34, 0, {0, 700, 1400, 2800}, [](Settings& c, FrameInput&) { useSample(c, 4); }},
        {"mix_play", look(kBackNone, 0), 12, 34, 0, {0, 700, 1400, 2800}, [](Settings& c, FrameInput&) { useSample(c, 5); }},
        {"back_weather_storm", look(kBackWeather, 0), 12, 34, 0, slow,
         [](Settings&, FrameInput& in) { in.weather.code = 95; }},
        {"style_palette", look(kBackNone, 10, kStylePalette), 12, 34, 0, {0}, nullptr},
        {"style_rainbow", look(kBackNone, 0, kStyleRainbow), 12, 34, 0, {0}, nullptr},
        {"style_inverse", look(kBackNone, 0, kStyleInverse), 12, 34, 0, {0}, nullptr},
        {"style_glow", look(kBackNone, 0, kStyleGlow), 12, 34, 0, {0}, nullptr},
        {"font_plain", look(kBackNone, 0), 20, 48, 0, {0}, [](Settings& c, FrameInput&) { c.look.font = 0; }},
        {"font_wide", look(kBackNone, 0), 20, 48, 0, {0}, [](Settings& c, FrameInput&) { c.look.font = 2; }},
        {"trans_fade", look(kBackNone, 0, kStyleSolid, kTransFade), 9, 58, 0, trans, nullptr},
        {"trans_roll", look(kBackNone, 0, kStyleSolid, kTransRoll), 9, 58, 0, trans, nullptr},
        {"trans_fall", look(kBackNone, 0, kStyleSolid, kTransFall), 9, 58, 0, trans, nullptr},
        {"trans_dissolve", look(kBackNone, 0, kStyleSolid, kTransDissolve), 9, 58, 0, trans, nullptr},
        {"ring", look(kBackNone, 0), 12, 34, 0, {0, 7000, 31000, 52000},
         [](Settings& c, FrameInput&) { c.ring = 1; }},
        {"temperature", look(kBackNoise, 13), 12, 30, 29, {0, 1150, 3000, 6900},
         [](Settings& c, FrameInput&) { c.tempEvery = 5; }},
        {"chime_wave", look(kBackNone, 0), 12, 59, 59, {1100, 1600, 2400, 3500},
         [](Settings& c, FrameInput&) { c.chime = kChimeWave; }},
        {"chime_fireworks", look(kBackNone, 0), 12, 59, 59, {1300, 1800, 2600, 3800},
         [](Settings& c, FrameInput&) { c.chime = kChimeFireworks; }},
        {"ip", look(kBackFire, 1), 12, 34, 0, {0, 1000, 2600, 4000, 5400, 6800, 8200, 10000},
         [](Settings&, FrameInput&) { engineShowText("192.168.1.42", 1000000); }},
        {"night", look(kBackFire, 1), 23, 30, 0, {0}, [](Settings& c, FrameInput&) { c.nightSrc = kNightSchedule; }},
        // power-on: the intro, then the blue setup dashes
        {"intro", look(kBackNone, 0), 12, 0, 0, {0, 300, 600, 900, 1200, 1500, 1900, 2600},
         [](Settings&, FrameInput& in) {
             in.timeValid = false;
             in.noNetwork = true;
         },
         nullptr, 400},
        // a tap at 1 s: gradient to fire, with the scene dots
        {"crossfade", look(kBackGradient, 23), 12, 34, 0, {900, 1150, 1300, 1450, 1650, 2400},
         nullptr,
         [](Settings& c, FrameInput& in, int t) {
             if (t == 1000) {
                 c.look = look(kBackFire, 1);
                 engineShowIndex(2, 6, in.ms);
             }
         }},
        // 23:00 with the night from 23: the look and brightness fade to the night
        {"night_fade", look(kBackPlasma, 9), 22, 59, 59, {900, 1100, 1300, 1500, 1800, 2600},
         [](Settings& c, FrameInput&) {
             c.nightSrc = kNightSchedule;
             c.bright = 200;
         }},
    };
    // each scenario in its own process: the effects keep state in statics
    for (const auto& s : list) {
        const pid_t pid = fork();
        if (pid == 0) {
            run(s, out);
            _exit(0);
        }
        int status = 0;
        waitpid(pid, &status, 0);
        if (!WIFEXITED(status) || WEXITSTATUS(status)) {
            fprintf(stderr, "%s failed\n", s.name.c_str());
            return 1;
        }
    }
    // the factory scenes, one frame each
    {
        const pid_t pid = fork();
        if (pid == 0) {
            Image img(kFrameW, kFrameH * kFactoryScenes);
            static Rgb fb[LED_COUNT];
            for (int k = 0; k < kFactoryScenes; k++) {
                Settings cfg;
                defaultSettings(cfg);
                cfg.look = cfg.scenes[k];
                cfg.autoBright = 0;
                cfg.bright = 255;
                cfg.nightSrc = kNightOff;
                FrameInput in{};
                in.timeValid = true;
                in.light = 600;
                in.hour = 14;  // daylight for the sky
                in.minute = 25;
                in.utc = 1782000000 - 1782000000 % 86400 + 11 * 3600 + 25 * 60;
                uint8_t bright = 0;
                for (int t = 0; t <= 3000; t += 20) {  // past the crossfade from the last scene
                    in.ms = 1000000 + k * 10000 + t;
                    in.second = t / 1000;
                    in.milli = t % 1000;
                    bright = engineRender(cfg, in, fb);
                }
                drawFrame(img, k, fb, bright);
            }
            img.save(out + "/scenes.ppm");
            _exit(0);
        }
        int status = 0;
        waitpid(pid, &status, 0);
    }
    // the digits against hard backgrounds as the eye sees them: each look
    // with the background not giving way (left) and with the default
    // (right), from the same moment
    {
        auto ink = [](Look l, uint32_t c) {
            l.r = c >> 16, l.g = c >> 8, l.b = c;
            return l;
        };
        const std::vector<Look> hard = {
            ink(look(kBackFire, 1), 0xffbe78),       ink(look(kBackLava, 15), 0xff7000),
            look(kBackGradient, 10, kStylePalette), ink(look(kBackPlasma, 9), 0xff3090),
            ink(look(kBackNoise, 30, kStyleGlow), 0x30ff40), ink(look(kBackSky, 0), 0x00e0ff),
        };
        const int w = kFrameW, h = kFrameH;
        const size_t bytes = size_t(2 * w) * h * hard.size() * 3;
        auto* shared = static_cast<uint8_t*>(mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0));
        for (size_t k = 0; k < hard.size(); k++)
            for (int side = 0; side < 2; side++) {
                const pid_t pid = fork();
                if (pid) {
                    int status = 0;
                    waitpid(pid, &status, 0);
                    continue;
                }
                Settings cfg;
                defaultSettings(cfg);
                cfg.look = hard[k];
                cfg.look.backBright = 200;
                cfg.autoBright = 0;
                cfg.bright = 255;
                cfg.nightSrc = kNightOff;
                cfg.chime = kChimeOff;
                if (!side) cfg.contrast = 0;
                FrameInput in{};
                in.timeValid = true;
                in.hour = 14;
                in.minute = 25;
                in.milli = 300;
                in.utc = 1782000000 - 1782000000 % 86400 + 11 * 3600 + 25 * 60;
                static Rgb fb[LED_COUNT];
                uint8_t bright = 0;
                for (int t = 0; t <= 2000; t += 20) {
                    in.ms = 2000000 + t;
                    bright = engineRender(cfg, in, fb);
                }
                Image one(w, h);
                drawFrame(one, 0, fb, bright, true);
                for (int y = 0; y < h; y++)
                    memcpy(&shared[((k * h + y) * 2 * w + side * w) * 3], &one.px[y * w * 3], w * 3);
                _exit(0);
            }
        Image img(2 * w, h * int(hard.size()));
        memcpy(img.px.data(), shared, bytes);
        munmap(shared, bytes);
        img.save(out + "/contrast.ppm");
    }
    // the button hold overlay at a few points of the ring
    {
        // hold at 2.4, 3.2, 4.0 s, waiting for the second hold with 4 and
        // 1.5 s left, the second hold at 1 and 2.5 s
        const std::vector<uint16_t> steps = {10000, 31000, 52000, 52000, 19000, 21845, 54613};
        Image img(kFrameW, kFrameH * int(steps.size()));
        static Rgb fb[LED_COUNT];
        for (size_t k = 0; k < steps.size(); k++) {
            const bool confirm = k >= 3;
            if (k >= 5) engineDrawFill(fb, steps[k]);
            else engineDrawHold(fb, confirm ? (k == 3 ? 52428 : 19660) : steps[k], 0, confirm);
            drawFrame(img, int(k), fb, 255);
        }
        img.save(out + "/hold.ppm");
    }
    // the pairing prompt, the access point's hold label and its scrolling address
    {
        Image img(kFrameW, kFrameH * 2);
        static Rgb fb[LED_COUNT];
        engineDrawLabel(fb, "BT", Rgb{40, 140, 255});
        drawFrame(img, 0, fb, 255);
        engineDrawHold(fb, 31000, 0, false, true);
        drawFrame(img, 1, fb, 255);
        img.save(out + "/bt_ap.ppm");
    }
    {
        const pid_t pid = fork();
        if (pid == 0) {
            run({"ap_text", look(kBackNone, 0), 12, 34, 0, {0, 2000, 4000, 6000, 8000, 10000, 12000, 14000},
                 [](Settings&, FrameInput&) { engineShowText("192.168.4.1  PASS 12345678", 1000000); }},
                out);
            _exit(0);
        }
        int status = 0;
        waitpid(pid, &status, 0);
    }
    // a firmware update coming in
    {
        const std::vector<uint16_t> steps = {3300, 27500, 65535};
        Image img(kFrameW, kFrameH * int(steps.size()));
        static Rgb fb[LED_COUNT];
        for (size_t k = 0; k < steps.size(); k++) {
            engineDrawUpdate(fb, steps[k]);
            drawFrame(img, int(k), fb, 255);
        }
        img.save(out + "/update.ppm");
    }
    printf("%zu scenarios written to %s\n", list.size(), out.c_str());
    return 0;
}
