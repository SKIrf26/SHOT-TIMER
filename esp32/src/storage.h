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
uint32_t version();  // bumps on every change to the strings

// Writes history.csv, uspsa.csv, ipsc.csv and issf.csv to /stagetimer on the SD card.
// Returns false without an SD card.
bool exportCsv();
String csv();
bool writeExport(const char *name, const String &text);  // /stagetimer/<name> on the SD card

// Shots fired counter: lifetime count kept in flash.
// The phone's own hotspot, for the "join my phone" link mode (kept out of the settings JSON).
String hotspotSsid();
String hotspotPass();
void setHotspot(const String &ssid, const String &pass);

uint32_t lifetimeShots();
void setLifetimeShots(uint32_t n);
void writeAllJson(Print &out);
}  // namespace Storage
