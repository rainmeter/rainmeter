// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "String.h"

namespace ProcessUtil {

using EnumerateProcessesCallback = void (*)(UString name, void* context);

void EnumerateProcesses(EnumerateProcessesCallback onProcess, void* context);
bool IsProcessRunningCached(UStringView lowercaseName);

}  // namespace ProcessUtil
