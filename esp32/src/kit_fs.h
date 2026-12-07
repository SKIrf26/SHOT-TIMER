// File access for the range kit (LittleFS on the internal flash). The simulator has its own version.
#pragma once

#include <Arduino.h>
#include <functional>

namespace KitFs {
bool begin();      // mounts; wipes the storage if the last two start-ups never finished loading
void bootDone();   // start-up got through loading the kit
void loop();  // moves voice-note audio between the audio task and flash
String read(const String &path);
bool write(const String &path, const String &data);
bool remove(const String &path);
bool voiceCheck(const String &path);                              // valid (repairs a cut-short note) or removed
void removeOrphans(const std::function<bool(uint32_t)> &keep);  // voice files of deleted flags, temp files
bool format();                                                   // erase everything (last-resort recovery)
}  // namespace KitFs
