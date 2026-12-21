// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "TimeUtil.h"

#include <chrono>

namespace TimeUtil {

int64_t Now()
{
	using Ticks = std::chrono::duration<int64_t, std::ratio<1, TicksPerSecond>>;
	return UnixEpoch + std::chrono::duration_cast<Ticks>(std::chrono::system_clock::now().time_since_epoch()).count();
}

}  // namespace TimeUtil
