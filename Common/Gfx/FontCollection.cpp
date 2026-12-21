// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "FontCollection.h"
#include <algorithm>

namespace Gfx {

FontCollection::FontCollection() = default;

UINT32 FormatFontFamilies(std::vector<UString>& names, UString& families)
{
	std::sort(names.begin(), names.end());
	names.erase(std::unique(names.begin(), names.end()), names.end());

	families.clear();
	for (size_t i = 0; i < names.size(); ++i)
	{
		if (i != 0) families += USTR(", ");
		families += names[i];
	}

	return (UINT32)names.size();
}

}  // namespace Gfx
