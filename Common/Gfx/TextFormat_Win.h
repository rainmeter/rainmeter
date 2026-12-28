// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "TextInlineOption.h"
#include "Types.h"
#include <d2d1_1.h>
#include <dwrite_1.h>
#include <wrl/client.h>
#include <variant>
#include <vector>

namespace Gfx {

// The brushes a gradient option draws with. Since a range can be spread across several lines, it is
// split into the inner ranges the layout puts it on, each with a brush of its own.
struct InlineGradientCache
{
	struct Sub
	{
		std::vector<DWRITE_TEXT_RANGE> innerRanges;
		std::vector<Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush>> brushes;
	};

	// One entry per range the option applies to.
	std::vector<Sub> subs;
};

// The bitmap a shadow option is built from. It is kept between draws, and only recreated when the
// position or the DPI it was drawn at changes.
struct InlineShadowCache
{
	Microsoft::WRL::ComPtr<ID2D1Bitmap> bitmap;
	Microsoft::WRL::ComPtr<ID2D1BitmapRenderTarget> bitmapTarget;
	Gfx::Rect previousPosition = Gfx::Rect(-1.0f, -1.0f, -1.0f, -1.0f);
};

// An inline option as it is used: the option itself, the ranges of the text it applies to, and the
// device resources built from it, for the two options that have any.
struct TextInlineOptionState
{
	TextInlineOption option;
	std::vector<DWRITE_TEXT_RANGE> ranges;
	std::variant<std::monostate, InlineGradientCache, InlineShadowCache> cache;
};

struct PlatformTextFormat
{
	Microsoft::WRL::ComPtr<IDWriteTextFormat> m_TextFormat;
	Microsoft::WRL::ComPtr<IDWriteFont> m_Font;

	Microsoft::WRL::ComPtr<IDWriteTextLayout> m_TextLayout;
	Microsoft::WRL::ComPtr<IDWriteInlineObject> m_InlineEllipsis;

	bool m_HasWeightChanged = false;

	// Used to emulate GDI+ behaviour.
	float m_ExtraHeight = 0.0f;
	float m_LineGap = 0.0f;

	// Contains all the inline options for the layout.
	std::vector<TextInlineOptionState> m_InlineOptions;
	bool m_HasInlineOptionsChanged = false;
};

}  // namespace Gfx
