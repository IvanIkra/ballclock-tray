// Strings from outside (network names, phone names) into JSON.
#pragma once
#include <Arduino.h>

inline void jsonString(String& j, const char* s) {
    j += '"';
    for (; *s; s++) {
        const uint8_t c = *s;
        if (c < 32) continue;
        if (c == '"' || c == '\\') j += '\\';
        j += char(c);
    }
    j += '"';
}
