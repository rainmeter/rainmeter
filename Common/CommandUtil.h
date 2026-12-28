// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "String.h"

namespace CommandUtil {

void Execute(const UString& file, const UString& args = {});
void PlaySoundFile(const UString& file, bool loop);
void StopSound();

}  // namespace CommandUtil
