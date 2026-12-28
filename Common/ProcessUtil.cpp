// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "ProcessUtil.h"
#include "Map.h"
#include "StringUtil.h"
#include "TimeUtil.h"

namespace ProcessUtil {

bool IsProcessRunningCached(UStringView lowercaseName)
{
	static StringSet s_Processes;
	static uint64_t s_LastUpdate = 0;
	const uint64_t updateInterval = 250;

	const uint64_t tick = TimeUtil::GetTick();
	if (!s_LastUpdate || tick - s_LastUpdate >= updateInterval)
	{
		s_LastUpdate = tick;
		s_Processes.clear();
		EnumerateProcesses([](UString name, void* context)
		{
			StringUtil::ToLowerCase(name);
			((StringSet*)context)->insert(std::move(name));
		}, &s_Processes);
	}

	return s_Processes.contains(lowercaseName);
}

}  // namespace ProcessUtil
