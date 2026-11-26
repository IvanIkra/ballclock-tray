// Mock-up light test: cycles through the checks for the three balls
// (A, B, C in strip order). Data goes out of GPIO3 (RX) via DMA, the same
// pin and driver the final clock uses. Serial is TX-only and prints the
// current step; press RESET to start over.

#include <Arduino.h>
#include <NeoPixelBus.h>

constexpr uint16_t kLeds = 3;
constexpr uint32_t kStepMs = 8000;

// GPIO3 is fixed for the DMA method.
NeoPixelBus<NeoGrbFeature, NeoEsp8266Dma800KbpsMethod> strip(kLeds);

struct Step {
    const char* name;
    RgbColor color;
    uint8_t bri;    // 0..255
    int8_t only;    // -1 = all balls, otherwise the lit ball index
    bool rainbow;
};

const RgbColor kWhite(255, 255, 255);
const RgbColor kWarm(255, 167, 87);

const Step kSteps[] = {
    {"white 50%", kWhite, 128, -1, false},
    {"white 100%", kWhite, 255, -1, false},
    {"white min", kWhite, 2, -1, false},
    {"red", RgbColor(255, 0, 0), 128, -1, false},
    {"green", RgbColor(0, 255, 0), 128, -1, false},
    {"blue", RgbColor(0, 0, 255), 128, -1, false},
    {"warm", kWarm, 128, -1, false},
    {"only B, white 100%", kWhite, 255, 1, false},
    {"only B, red", RgbColor(255, 0, 0), 255, 1, false},
    {"only B, white min", kWhite, 2, 1, false},
    {"rainbow", kWhite, 128, -1, true},  // must stay last (GRADIENT_ONLY)
};
constexpr size_t kStepCount = sizeof(kSteps) / sizeof(kSteps[0]);

RgbColor scaled(const RgbColor& c, uint8_t bri) {
    return RgbColor(c.R * bri / 255, c.G * bri / 255, c.B * bri / 255);
}

void setup() {
    Serial.begin(115200, SERIAL_8N1, SERIAL_TX_ONLY);
    strip.Begin();  // takes over GPIO3
    strip.Show();
}

void loop() {
    static size_t last = SIZE_MAX;
#ifdef GRADIENT_ONLY
    const size_t idx = kStepCount - 1;  // the rainbow step only
#else
    const size_t idx = (millis() / kStepMs) % kStepCount;
#endif
    const Step& s = kSteps[idx];
    if (idx != last) {
        last = idx;
        Serial.printf("step %u/%u: %s\n", unsigned(idx + 1), unsigned(kStepCount), s.name);
    }
    for (uint16_t i = 0; i < kLeds; i++) {
        RgbColor c;
        if (s.rainbow) {
            float hue = fmodf(millis() / 4000.0f + i / float(kLeds), 1.0f);
            c = RgbColor(HsbColor(hue, 1.0f, s.bri / 255.0f));
        } else if (s.only < 0 || s.only == i) {
            c = scaled(s.color, s.bri);
        }
        strip.SetPixelColor(i, c);
    }
    strip.Show();
    delay(20);
}
