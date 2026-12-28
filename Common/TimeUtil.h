// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <cstdint>

namespace TimeUtil {

// Rainmeter stores time in 100-nanosecond ticks since January 1, 1601.
inline constexpr int64_t TicksPerSecond = 10000000;

// Monotonic time in milliseconds, including time spent asleep. Use differences to measure elapsed time.
uint64_t GetTick();

}  // namespace TimeUtil
