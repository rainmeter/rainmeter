// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "String.h"

namespace CrashDump {

void Initialize(UString dumpFolderPath, UString comment);
bool DidFindRepeatedCrashes();

}  // namespace CrashDump
