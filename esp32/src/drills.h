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
}
