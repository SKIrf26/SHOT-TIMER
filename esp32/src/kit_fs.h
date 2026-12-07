// File access for the range kit (LittleFS on the internal flash). The simulator has its own version.
#pragma once

#include <Arduino.h>

namespace KitFs {
bool begin();
void loop();  // moves voice-note audio between the audio task and flash
String read(const String &path);
bool write(const String &path, const String &data);
bool remove(const String &path);
}  // namespace KitFs
