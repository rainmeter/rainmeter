// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "TimeUtil.h"

namespace TimeUtil {

uint64_t GetTick()
{
	return ::GetTickCount64();
}

}  // namespace TimeUtil
