// Settings kept in flash (EEPROM emulation).
#pragma once
#include <Arduino.h>
#include <EEPROM.h>

enum Mode : uint8_t {
    kModeClock,     // digits in the chosen colour on black
    kModeGradient,  // white digits over a slow soft gradient
    kModeRainbow,   // rainbow digits on black
    kModeInverse,   // the whole field in colour, digits dark
    kModeAurora,    // moving rainbow field, digits dark
    kModeNight,     // dim red digits
    kModeCount
};

static const char* const kModeNames[kModeCount] = {
    "Clock", "Gradient", "Rainbow digits", "Inverse", "Aurora", "Night",
};

struct Settings {
    uint32_t magic;
    uint8_t mode;
    uint8_t r, g, b;        // digit colour
    uint8_t bright;         // manual brightness, 1..255
    uint8_t autoBright;     // follow the light sensor
    uint8_t brightMin;      // auto brightness range
    uint8_t brightMax;
    uint8_t nightOn;        // night mode by schedule
    uint8_t nightFrom;      // hour, local time
    uint8_t nightTo;
    uint8_t nightBright;
    uint16_t maxMilliamps;  // current limit for the strip
    char tz[40];            // POSIX TZ string
};

static constexpr uint32_t kSettingsMagic = 0xBC1C0002;

inline void defaultSettings(Settings& s) {
    s = Settings{};
    s.magic = kSettingsMagic;
    s.mode = kModeClock;
    s.r = 255;
    s.g = 190;
    s.b = 120;
    s.bright = 120;
    s.autoBright = 1;
    s.brightMin = 8;
    s.brightMax = 200;
    s.nightOn = 1;
    s.nightFrom = 23;
    s.nightTo = 7;
    s.nightBright = 6;
    s.maxMilliamps = 2500;
    strlcpy(s.tz, "MSK-3", sizeof(s.tz));  // Moscow, UTC+3, no DST
}

inline void loadSettings(Settings& s) {
    EEPROM.begin(sizeof(Settings));
    EEPROM.get(0, s);
    if (s.magic != kSettingsMagic || s.mode >= kModeCount) defaultSettings(s);
    s.tz[sizeof(s.tz) - 1] = 0;
}

inline void saveSettings(const Settings& s) {
    EEPROM.put(0, s);
    EEPROM.commit();
}
