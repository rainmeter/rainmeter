// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/WinTypes.h"

inline UINT GetUniqueID()
{
	static UINT id = 0;
	return id++;
}

template <typename T>
UINT TypeID() { static UINT id = GetUniqueID(); return id; }
