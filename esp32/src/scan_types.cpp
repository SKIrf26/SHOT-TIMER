// Target types for Shot Scan (shared with the simulator).
#include "scan.h"

namespace Scan {

static const TargetType TYPES[] = {
    {"issf10p", "ISSF 10 m air pistol", 11.5f, 16.0f, 10, 59.5f, 5.0f, 4.5f},
    {"issf10r", "ISSF 10 m air rifle", 0.5f, 5.0f, 10, 30.5f, 0.0f, 4.5f},
    {"issf25p", "ISSF 25 / 50 m pistol", 50.0f, 50.0f, 10, 200.0f, 25.0f, 5.6f},
    {"issf50r", "ISSF 50 m rifle", 10.4f, 16.0f, 10, 112.4f, 5.0f, 5.6f},
    {"inch", "Bullseye, 1 in. rings", 25.4f, 50.8f, 10, 177.8f, 0.0f, 9.0f},
};
static constexpr int N_TYPES = sizeof(TYPES) / sizeof(TYPES[0]);

const TargetType *targetTypes(int &n) {
    n = N_TYPES;
    return TYPES;
}
const TargetType *targetType(const String &key) {
    for (auto &t : TYPES)
        if (key == t.key) return &t;
    return &TYPES[0];
}

}  // namespace Scan
