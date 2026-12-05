// Settings in NVS flash, shot strings on the microSD card (/stagetimer/strings.json, same fields as the
// Android app's strings.json), CSV export next to it.
#pragma once

#include "models.h"

namespace Storage {
void begin();  // call after the display is up (SD shares its SPI bus)
bool sdOk();

TimerSettings loadSettings();
void saveSettings(const TimerSettings &s);

int tzOffsetMin();
void setTzOffsetMin(int m);

// Newest first.
const std::vector<ShotString> &strings();
const ShotString *get(const String &id);
void save(const ShotString &s);  // insert or replace by id
void remove(const String &id);
uint32_t highestNumber();

// Writes /stagetimer/history.csv. Returns false without an SD card.
bool exportCsv();
String csv();
void writeAllJson(Print &out);
}  // namespace Storage
