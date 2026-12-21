// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "GradientStopCollection.h"
#include "Types.h"
#include "../String.h"
#include <variant>

namespace Gfx {

using FontStretch = int;
using FontWeight = int;
using FontFeatureTag = uint32_t;

constexpr FontFeatureTag MakeFontFeatureTag(UChar a, UChar b, UChar c, UChar d)
{
	return (FontFeatureTag)((uint32_t)(uint8_t)a | ((uint32_t)(uint8_t)b << 8) | ((uint32_t)(uint8_t)c << 16) | ((uint32_t)(uint8_t)d << 24));
}

enum class CaseType : BYTE
{
	Lower,
	Upper,
	Proper,
	Sentence,
	None
};

// The inline options, already parsed. Turning what a skin writes in InlineSetting into one of these
// is the caller's job - see MeterStringBase. They are values, so that the options a read ends up
// with can be compared against the ones already in use to tell whether anything changed.
namespace InlineSetting {

struct Case
{
	CaseType type;
	bool operator==(const Case& other) const = default;
};

struct CharacterSpacing
{
	// FLT_MAX leaves the spacing to the layout, and a negative advance width leaves the width to it.
	FLOAT leading;
	FLOAT trailing;
	FLOAT advanceWidth;
	bool operator==(const CharacterSpacing& other) const = default;
};

struct Color
{
	Gfx::Color color;
	bool operator==(const Color& other) const { return color == other.color; }
};

struct Face
{
	UString face;
	bool operator==(const Face& other) const = default;
};

struct GradientColor
{
	FLOAT angle;
	Gfx::GradientStopCollection stops;
	bool altGamma;

	bool operator==(const GradientColor& other) const = default;
};

struct Italic
{
	bool operator==(const Italic& other) const = default;
};

struct None
{
	bool operator==(const None& other) const = default;
};

struct Oblique
{
	bool operator==(const Oblique& other) const = default;
};

struct Shadow
{
	FLOAT blur;
	Gfx::Point offset;
	Gfx::Color color;

	bool operator==(const Shadow& other) const
	{
		return blur == other.blur && offset.x == other.offset.x && offset.y == other.offset.y &&
			color == other.color;
	}
};

struct Size
{
	FLOAT size;
	bool operator==(const Size& other) const = default;
};

struct Stretch
{
	FontStretch stretch;
	bool operator==(const Stretch& other) const = default;
};

struct Strikethrough
{
	bool operator==(const Strikethrough& other) const = default;
};

struct Typography
{
	FontFeatureTag tag;
	UINT32 parameter;
	bool operator==(const Typography& other) const = default;
};

struct Underline
{
	bool operator==(const Underline& other) const = default;
};

struct Weight
{
	FontWeight weight;
	bool operator==(const Weight& other) const = default;
};

}  // namespace InlineSetting

using TextInlineSetting = std::variant<
	InlineSetting::Case,
	InlineSetting::CharacterSpacing,
	InlineSetting::Color,
	InlineSetting::Face,
	InlineSetting::GradientColor,
	InlineSetting::Italic,
	InlineSetting::None,
	InlineSetting::Oblique,
	InlineSetting::Shadow,
	InlineSetting::Size,
	InlineSetting::Stretch,
	InlineSetting::Strikethrough,
	InlineSetting::Typography,
	InlineSetting::Underline,
	InlineSetting::Weight>;

struct TextInlineOption
{
	// The text the setting applies to. Never empty - ".*" is the pattern that matches everything.
	UString pattern;
	TextInlineSetting setting;

	bool operator==(const TextInlineOption& other) const = default;
};

struct TextInlineRange
{
	UINT32 start;
	UINT32 length;
	bool operator==(const TextInlineRange& other) const = default;
};

}  // namespace Gfx
