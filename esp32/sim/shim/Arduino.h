// Host shim: just enough of Arduino for the UI code to build on a PC.
#pragma once
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include "WString.h"
#include "Print.h"
#ifdef __cplusplus
extern "C" {
#endif
#include "stdlib_noniso.h"
#ifdef __cplusplus
}
#endif
uint32_t millis();
void delay(uint32_t ms);
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
using std::max;
using std::min;
