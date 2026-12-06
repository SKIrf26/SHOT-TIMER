#pragma once
#include "timer.h"
struct SimState {
    TimerState timer;
    int battery = 76;
    bool wifi = false;
    uint32_t counter = 0;
};
extern SimState sim;
extern uint32_t simClockOffset;
void simFinishString(const std::vector<double> &times, StartMode mode);
void simShot(float db);
