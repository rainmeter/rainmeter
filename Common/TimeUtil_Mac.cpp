// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "TimeUtil.h"

#include <CoreFoundation/CFTimeZone.h>

namespace TimeUtil {

uint64_t GetTick()
{
	return clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW) / 1000000;
}

int64_t LocalOffset()
{
	const auto now = std::time(nullptr);
	std::tm local = {};
	return localtime_r(&now, &local) ? local.tm_gmtoff * TicksPerSecond : 0;
}

int64_t DaylightOffset()
{
	CFTimeZoneRef zone = CFTimeZoneCopySystem();
	const auto offset = CFTimeZoneGetDaylightSavingTimeOffset(zone, CFAbsoluteTimeGetCurrent());
	CFRelease(zone);
	return (int64_t)offset * TicksPerSecond;
}

bool ToCalendarTime(int64_t ticks, std::tm& result)
{
	// The measure already applied its offset, so don't apply the local time zone again.
	const std::time_t seconds = ticks / TicksPerSecond - UnixEpoch / TicksPerSecond;
	return gmtime_r(&seconds, &result) != nullptr;
}

}  // namespace TimeUtil
