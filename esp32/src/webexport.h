// Wi-Fi export: the timer runs its own hotspot and serves a page listing every string,
// with CSV and JSON downloads. Opening the page also sets the timer's clock from the phone.
#pragma once

#include <Arduino.h>

namespace WebExport {
void start();
void stop();
bool running();
void loop();  // call from the UI loop while running
String ssid();
String password();
String url();
uint32_t clockSyncCount();  // bumps when a browser set the clock
}  // namespace WebExport
