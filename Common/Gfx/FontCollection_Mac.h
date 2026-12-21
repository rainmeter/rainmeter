// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../String.h"
#include <CoreText/CoreText.h>
#include <vector>

namespace Gfx {

struct PlatformFontCollection
{
	CTFontRef CreateFont(CFStringRef name, CGFloat size, int weight, bool italic) const;
	std::vector<CTFontDescriptorRef> m_Descriptors;
};

}  // namespace Gfx
