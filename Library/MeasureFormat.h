// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "fmt/xchar.h"
#include <string>
#include <string_view>

namespace MeasureFormat {

template<typename GetValue>
bool ReplaceMeasures(UString& text, size_t count, GetValue getValue)
{
	if (text.find(USTR('%')) == UString::npos) return false;

	bool replaced = false;
	// Replace %10 before %1 so that the shorter name doesn't match part of the longer one.
	for (size_t i = count; i > 0; --i)
	{
		const UString token = fmt::format(USTR("%{}"), i);

		const UStringView value = getValue(i - 1);
		size_t pos = 0;
		while ((pos = text.find(token, pos)) != UString::npos)
		{
			text.replace(pos, token.size(), value);
			pos += value.length();
			replaced = true;
		}
	}

	return replaced;
}

}  // namespace MeasureFormat
