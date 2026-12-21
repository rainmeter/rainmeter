// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "TextFormat.h"
#include <algorithm>

namespace Gfx {

TextFormat::TextFormat() = default;

bool TextFormat::SetInlineOptions(const std::vector<TextInlineOption>& options)
{
	const bool isSame = m_InlineOptions.size() == options.size() &&
		std::equal(options.begin(), options.end(), m_InlineOptions.begin(),
			[](const auto& option, const auto& current) { return option == current.option; });
	if (isSame) return false;

	m_InlineOptions.clear();
	m_InlineOptions.reserve(options.size());
	for (const auto& option : options)
	{
		m_InlineOptions.push_back({ option });
	}

#ifdef _WIN32
	m_HasInlineOptionsChanged = true;
#else
	ClearLayout();
#endif  // _WIN32

	return true;
}

const UString& TextFormat::ApplyInlineCase(const UString& srcStr, UString& buffer) const
{
	// Most strings have no case option at all, so |buffer| is only filled (and |srcStr| only
	// copied) once one is actually found.
	const UString* str = &srcStr;

	for (size_t i = 0; i < m_InlineOptions.size(); ++i)
	{
		const auto& state = m_InlineOptions[i];
		if (const auto* setting = std::get_if<InlineSetting::Case>(&state.option.setting))
		{
			if (str != &buffer)
			{
				buffer.assign(srcStr);
				str = &buffer;
			}

			ApplyCase(buffer, i, setting->type);
		}
	}

	return *str;
}

}  // namespace Gfx
