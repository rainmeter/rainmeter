// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "TextInlineOption.h"
#include <CoreText/CoreText.h>
#include <vector>

namespace Gfx {

struct PlatformTextFormat
{
	struct Line
	{
		CTLineRef text;
		float width;
		float baseline;
		float height;
		CFRange range;
	};

	struct InlineOptionState
	{
		TextInlineOption option;
		std::vector<TextInlineRange> ranges;
	};

	CTFontRef m_TextFormat = nullptr;
	float m_LastWidth = 0;
	float m_LastHeight = 0;
	bool m_LastWrap = false;
	bool m_LastTrim = false;
	bool m_LastGdiEmulation = false;
	bool m_HasLayout = false;
	Gfx::Size m_LayoutSize = {};
	std::vector<Line> m_Lines;
	std::vector<InlineOptionState> m_InlineOptions;
};

}  // namespace Gfx
