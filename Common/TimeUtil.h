// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <cstdint>
#include <ctime>

namespace TimeUtil {

// Rainmeter stores time in 100-nanosecond ticks since January 1, 1601.
inline constexpr int64_t TicksPerSecond = 10000000;
inline constexpr int64_t UnixEpoch = 11644473600 * TicksPerSecond;

// Monotonic time in milliseconds, including time spent asleep. Use differences to measure elapsed time.
uint64_t GetTick();

#ifndef _WIN32
int64_t Now();
int64_t LocalOffset();
int64_t DaylightOffset();
bool ToCalendarTime(int64_t ticks, std::tm& result);
#endif

}  // namespace TimeUtil
