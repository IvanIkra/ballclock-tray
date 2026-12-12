// Wi-Fi: the home network (optional) and the backup access point. The home
// network is the one the Wi-Fi core keeps in NVS, so a clock set up by an
// older firmware stays on its network.
#pragma once
#include <Arduino.h>

void netBegin();
void netLoop(bool hasPhones);
bool netOnline();           // joined to the home network
bool netSaved();            // a home network is stored
const char* netSsid();      // of the stored network
const char* netStatus();    // "off", "connecting", "online", "failed"
const char* netReason();    // "", "password", "notfound", "noanswer"
uint32_t netRetries();      // since boot
uint32_t netRevision();     // grows when the status or the access point changes
// {"scanning":true} until a scan is done, then [{"ssid","rssi","secure"}, ...]
String netScan();
void netConnect(const String& ssid, const String& pass);
void netForget();

// Whether the settings page also answers on the home network. Off unless
// switched on, since the page has no password; the backup network has one.
bool netWebHome();
void netSetWebHome(bool on);

// The backup access point, BallClock-XXXX with its own password. It opens by
// itself while there is no phone and no home network, or for 15 minutes when
// asked (button, page).
bool apOn();
bool apAutomatic();
void apOpen();
void apClose();
void apTouch();  // a request came in: the 15 minutes start over
const char* apSsid();
const char* apPassword();
int apClients();
