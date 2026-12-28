// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "TextFormat.h"
#include <algorithm>

namespace Gfx {

TextFormat::TextFormat() = default;

TextFormat::~TextFormat()
{
	m_InlineOptions.clear();
}

bool TextFormat::SetInlineOptions(const std::vector<TextInlineOption>& options)
{
	const bool isSame = m_InlineOptions.size() == options.size() &&
		std::equal(options.begin(), options.end(), m_InlineOptions.begin(),
			[](const TextInlineOption& option, const TextInlineOptionState& current)
			{
				return option == current.option;
			});

	if (isSame) return false;

	// The device resources were built from the options that are being replaced, so they go with
	// them. They are built again when the layout the options changed is recreated.
	m_InlineOptions.clear();
	m_InlineOptions.reserve(options.size());
	for (const auto& option : options)
	{
		m_InlineOptions.push_back({ option });
	}

	m_HasInlineOptionsChanged = true;
	return true;
}

}  // namespace Gfx
