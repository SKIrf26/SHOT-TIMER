// Practice drills: well-known rifle and pistol drills, written up as short step-by-step lessons.
// Goal times are typical club-level and advanced benchmarks, not official standards.
#pragma once

#include <Arduino.h>

enum class DrillKind : uint8_t { PISTOL = 0, RIFLE };

struct Drill {
    DrillKind kind;
    const char *name;
    const char *summary;    // one line
    const char *distance;   // e.g. "7 yd"
    const char *target;     // e.g. "1 IPSC/USPSA target"
    int rounds;             // live rounds; 0 for dry fire
    const char *start;      // start position
    float par;              // seconds; 0 = not timed against a par
    const char *goal;       // what good looks like
    const char *steps[7];   // ends with nullptr
    const char *tip;
};

namespace Drills {
const Drill *list(DrillKind kind, int &count);
// Picture for a lesson card: card 0 is the overview, 1..n the steps. 0 = none (see drill_art.h).
uint8_t art(DrillKind kind, int index, int card);
// Unpacks one layer (0 ink, 1 accent) of a picture into ART_W/2 * ART_H bytes. False if it has no such layer.
bool unpackArt(uint8_t art, int layer, uint8_t *out);
// A YouTube search for this drill: always works and never points at a removed video.
String videoUrl(DrillKind kind, const Drill &d);
}
