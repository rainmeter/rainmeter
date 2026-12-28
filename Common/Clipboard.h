// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "String.h"
#include <optional>

namespace Clipboard {

void SetText(const UString& text);
std::optional<UString> GetText();

}  // namespace Clipboard
