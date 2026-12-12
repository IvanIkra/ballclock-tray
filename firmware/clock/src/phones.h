// The phones admitted by a touch of the button, by their Bluetooth identity
// address, kept in NVS apart from the settings.
#pragma once
#include <Arduino.h>

#include <string>

void phonesBegin();
bool phonesHas(const std::string& id);
int phonesCount();
// Admits a phone; when the list is full the one unseen longest goes, and its
// id is returned so its bond can go too.
std::string phonesAdd(const std::string& id, const std::string& name, uint32_t now);
void phonesSeen(const std::string& id, uint32_t now);  // now = unix time, 0 when unknown
void phonesForget(const std::string& id);
void phonesClear();
// [{"id":..,"name":..,"seen":unix or 0,"current":bool}, ...]
String phonesJson(const std::string& current);
