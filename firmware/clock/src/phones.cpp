#include "phones.h"

#include <Preferences.h>

#include "json.h"

static constexpr int kMax = 4;  // as many as the bonds NimBLE keeps
struct Phone {
    char id[13];    // 12 hex digits, empty when the slot is free
    char name[24];  // UTF-8
    uint32_t seen;  // unix time, 0 when the clock had none
};
static Phone phones[kMax];

static void save() {
    Preferences p;
    if (!p.begin("ballclock", false)) return;
    p.putBytes("phones", phones, sizeof(phones));
    p.end();
}

void phonesBegin() {
    Preferences p;
    if (p.begin("ballclock", true)) {
        if (p.getBytes("phones", phones, sizeof(phones)) != sizeof(phones)) memset(phones, 0, sizeof(phones));
        p.end();
    }
    for (auto& ph : phones) ph.id[sizeof(ph.id) - 1] = ph.name[sizeof(ph.name) - 1] = 0;
}

static Phone* find(const std::string& id) {
    if (id.empty()) return nullptr;
    for (auto& ph : phones)
        if (id == ph.id) return &ph;
    return nullptr;
}

bool phonesHas(const std::string& id) { return find(id) != nullptr; }

int phonesCount() {
    int n = 0;
    for (const auto& ph : phones) n += ph.id[0] != 0;
    return n;
}

std::string phonesAdd(const std::string& id, const std::string& name, uint32_t now) {
    if (id.empty()) return "";
    std::string dropped;
    Phone* slot = find(id);
    if (!slot)
        for (auto& ph : phones)
            if (!ph.id[0]) {
                slot = &ph;
                break;
            }
    if (!slot) {
        slot = &phones[0];
        for (auto& ph : phones)
            if (ph.seen < slot->seen) slot = &ph;
        dropped = slot->id;
    }
    strlcpy(slot->id, id.c_str(), sizeof(slot->id));
    size_t n = name.size() < sizeof(slot->name) - 1 ? name.size() : sizeof(slot->name) - 1;
    while (n && n < name.size() && (uint8_t(name[n]) & 0xC0) == 0x80) n--;  // at a whole character
    memcpy(slot->name, name.data(), n);
    slot->name[n] = 0;
    slot->seen = now;
    save();
    return dropped;
}

void phonesSeen(const std::string& id, uint32_t now) {
    Phone* ph = find(id);
    // written at most once a day: the flash would wear out
    if (!ph || !now || (ph->seen && now - ph->seen < 86400)) return;
    ph->seen = now;
    save();
}

void phonesForget(const std::string& id) {
    Phone* ph = find(id);
    if (!ph) return;
    memset(ph, 0, sizeof(*ph));
    save();
}

void phonesClear() {
    memset(phones, 0, sizeof(phones));
    save();
}

String phonesJson(const std::string& current) {
    String j = "[";
    for (const auto& ph : phones) {
        if (!ph.id[0]) continue;
        if (j.length() > 1) j += ',';
        j += F("{\"id\":");
        jsonString(j, ph.id);
        j += F(",\"name\":");
        jsonString(j, ph.name);
        j += F(",\"seen\":");
        j += ph.seen;
        j += F(",\"current\":");
        j += current == ph.id ? F("true}") : F("false}");
    }
    j += ']';
    return j;
}
