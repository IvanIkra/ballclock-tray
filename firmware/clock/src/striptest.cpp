// Strip test for the BallClock (env "striptest"), flashed over Wi-Fi at /update.
//
// Finds the pin the strip data wire is on. Every free GPIO of the SuperMini
// sends its own frame: on GPIO n the first n LEDs light up, green with every
// fifth one red, the rest stay dark. Count the lit LEDs to read the pin.
// The data is bit-banged, not sent through the RMT peripheral, so the test
// does not share the clock firmware's output path.
//
// GPIO 8 (button) and 9 (light sensor) stay inputs, 0, 45 and 46 are
// strapping pins, 19 and 20 are USB. The test joins the saved Wi-Fi and keeps
// /update, so the clock firmware goes back the same way.

#include <Arduino.h>
#include <ESPmDNS.h>
#include <HTTPUpdateServer.h>
#include <NeoPixelBus.h>
#include <WebServer.h>
#include <WiFi.h>

#include "layout.h"

using Bus = NeoPixelBus<NeoGrbFeature, NeoEsp32BitBangWs2812xMethod>;

static constexpr uint8_t kPins[] = {1, 2, 3, 4, 5, 6, 7, 10, 11, 12, 13, 43, 44};
static constexpr int kPinCount = sizeof(kPins);
static constexpr uint8_t kLevel = 40;  // low, so the test draws little current

Bus* buses[kPinCount];
WebServer server(80);
HTTPUpdateServer updater;
bool online = false;

void setup() {
    Serial.begin(115200);
    for (int i = 0; i < kPinCount; i++) {
        const uint8_t pin = kPins[i];
        buses[i] = new Bus(LED_COUNT, pin);
        buses[i]->Begin();
        for (int k = 0; k < LED_COUNT; k++) {
            RgbColor c(0, 0, 0);
            if (k < pin) c = (k + 1) % 5 == 0 ? RgbColor(kLevel, 0, 0) : RgbColor(0, kLevel, 0);
            buses[i]->SetPixelColor(k, c);
        }
    }
    WiFi.setHostname("ballclock");
    WiFi.mode(WIFI_STA);
    WiFi.begin();  // the network saved by the clock firmware
}

void loop() {
    if (!online && WiFi.status() == WL_CONNECTED) {
        online = true;
        MDNS.begin("ballclock");
        updater.setup(&server);
        server.on("/", [] {
            server.send(200, "text/plain",
                        "BallClock strip test: the number of lit LEDs is the GPIO of the data wire.\n"
                        "Flash the clock firmware back at /update\n");
        });
        server.begin();
        Serial.printf("online at %s\n", WiFi.localIP().toString().c_str());
    }
    if (online) server.handleClient();

    for (auto* b : buses) b->Show();  // resent all the time: a stray bit lasts one frame
    delay(30);
}
