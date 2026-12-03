// Host stub for the settings test: only what Gamepad/CImpulsEncoder use
#pragma once
#include <stdint.h>
#include <string.h>
#include <Lib/Platform/Platform.hpp>
inline unsigned long millis() { return Platform::NowMs(); }
inline long map(long x, long in_min, long in_max, long out_min, long out_max) {
	return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}
