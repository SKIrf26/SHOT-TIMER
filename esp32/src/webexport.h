#pragma once

#include <Arduino.h>

// Phone link: the timer's own hotspot (AP), or the timer joins the phone's hotspot (station) so the phone
// keeps its internet for video links. Either way the same phone app is served.
namespace WebExport {
enum class Link : uint8_t { OFF, AP, JOINING, JOINED, FAILED };
void start();                                          // timer's own hotspot
bool apStartFailed();                                  // the last start() could not bring the Wi-Fi up
uint32_t freeRamKb();                                  // internal RAM left (Wi-Fi needs it)
void join(const String &ssid, const String &pass);     // join the phone's hotspot
void stop();
bool running();  // anything but OFF
Link link();
void loop();  // call from the UI loop while running
String ssid();       // network name in use
String password();   // timer hotspot password
String url();
uint32_t clockSyncCount();  // bumps when a browser set the clock
}  // namespace WebExport
