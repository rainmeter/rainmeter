// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "TextFormat.h"
#include "FontCollection.h"
#include "Util/Geometry.h"

#include <cfloat>
#include <type_traits>
#include <algorithm>
#include <cmath>
#include <limits>

namespace Gfx {

namespace {

// Custom attributes carry Rainmeter inline options through Core Text layout.
const CFStringRef g_ColorEffect = CFSTR("RainmeterColorEffect");
const CFStringRef g_Strikethrough = CFSTR("RainmeterStrikethrough");
const CFStringRef g_LeadingSpacing = CFSTR("RainmeterLeadingSpacing");
const CFStringRef g_TrailingSpacing = CFSTR("RainmeterTrailingSpacing");

struct EffectRange
{
	size_t option;
	size_t range;
};

CFStringRef CreateShadowKey(size_t index)
{
	return CFStringCreateWithFormat(kCFAllocatorDefault, nullptr, CFSTR("RainmeterShadow%ld"), (long)index);
}

CFStringRef CreateString(UStringView text)
{
	return CFStringCreateWithCharacters(kCFAllocatorDefault, (const UniChar*)text.data(), text.size());
}

CFDictionaryRef CreateDictionary(const void** keys, const void** values, CFIndex count)
{
	return CFDictionaryCreate(kCFAllocatorDefault, keys, values, count, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

CFNumberRef CreateNumber(float value)
{
	return CFNumberCreate(kCFAllocatorDefault, kCFNumberFloatType, &value);
}

CGColorRef CreateColor(const Color& color)
{
	return CGColorCreateSRGB(color.r, color.g, color.b, color.a);
}

CFRange ClampRange(const TextInlineRange& range, CFIndex length)
{
	const CFIndex start = std::min((CFIndex)range.start, length);
	return CFRangeMake(start, std::min((CFIndex)range.length, length - start));
}

float GetNumber(CFAttributedStringRef text, CFIndex start, CFStringRef key)
{
	float result = 0.0f;
	CFNumberRef number = (CFNumberRef)CFAttributedStringGetAttribute(text, start, key, nullptr);
	if (number) CFNumberGetValue(number, kCFNumberFloatType, &result);
	return result;
}

void SetNumber(CFMutableAttributedStringRef text, CFRange range, CFStringRef key, float value)
{
	CFNumberRef number = CreateNumber(value);
	CFAttributedStringSetAttribute(text, range, key, number);
	CFRelease(number);
}

float GetWeightValue(int weight)
{
	return weight < 400 ? (weight - 400) / 399.0f : (weight - 400) / 599.0f;
}

int GetFontWeight(CTFontRef font)
{
	CFDictionaryRef traits = CTFontCopyTraits(font);
	float weight = 0.0f;
	CFNumberRef number = (CFNumberRef)CFDictionaryGetValue(traits, kCTFontWeightTrait);
	if (number) CFNumberGetValue(number, kCFNumberFloatType, &weight);
	CFRelease(traits);
	return (int)std::round(weight < 0.0f ? 400 + weight * 399.0f : 400 + weight * 599.0f);
}

CTFontRef CopyFontWithTrait(CTFontRef font, CFStringRef key, float value)
{
	CFNumberRef number = CreateNumber(value);
	const void* traitKeys[] = { key };
	const void* traitValues[] = { number };
	CFDictionaryRef traits = CreateDictionary(traitKeys, traitValues, 1);

	const void* keys[] = { kCTFontTraitsAttribute };
	const void* values[] = { traits };
	CFDictionaryRef attributes = CreateDictionary(keys, values, 1);
	CTFontDescriptorRef descriptor = CTFontDescriptorCreateWithAttributes(attributes);
	CTFontRef result = CTFontCreateCopyWithAttributes(font, 0, nullptr, descriptor);
	CFRelease(descriptor);
	CFRelease(attributes);
	CFRelease(traits);
	CFRelease(number);
	return result;
}

CTFontRef CopyFontWithFeature(CTFontRef font, const InlineSetting::Typography& setting)
{
	// OpenType tags are stored as four packed characters.
	const uint32_t tag = (uint32_t)setting.tag;
	const UniChar chars[] = { (UniChar)(tag & 255), (UniChar)((tag >> 8) & 255), (UniChar)((tag >> 16) & 255), (UniChar)((tag >> 24) & 255) };
	CFStringRef name = CFStringCreateWithCharacters(kCFAllocatorDefault, chars, 4);
	const int64_t value = setting.parameter;
	CFNumberRef parameter = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt64Type, &value);
	const void* featureKeys[] = { kCTFontOpenTypeFeatureTag, kCTFontOpenTypeFeatureValue };
	const void* featureValues[] = { name, parameter };
	CFDictionaryRef feature = CreateDictionary(featureKeys, featureValues, 2);

	const void* features[] = { feature };
	CFArrayRef array = CFArrayCreate(kCFAllocatorDefault, features, 1, &kCFTypeArrayCallBacks);

	const void* keys[] = { kCTFontFeatureSettingsAttribute };
	const void* values[] = { array };
	CFDictionaryRef attributes = CreateDictionary(keys, values, 1);
	CTFontDescriptorRef descriptor = CTFontDescriptorCreateWithAttributes(attributes);
	CTFontRef result = CTFontCreateCopyWithAttributes(font, 0, nullptr, descriptor);
	CFRelease(descriptor);
	CFRelease(attributes);
	CFRelease(array);
	CFRelease(feature);
	CFRelease(parameter);
	CFRelease(name);
	return result;
}

bool MatchesFontName(CTFontRef font, CFStringRef name)
{
	CFStringRef family = CTFontCopyFamilyName(font);
	CFStringRef full = CTFontCopyFullName(font);
	CFStringRef postScript = CTFontCopyPostScriptName(font);
	const bool match = CFStringCompare(family, name, kCFCompareCaseInsensitive) == kCFCompareEqualTo ||
		CFStringCompare(full, name, kCFCompareCaseInsensitive) == kCFCompareEqualTo ||
		CFStringCompare(postScript, name, kCFCompareCaseInsensitive) == kCFCompareEqualTo;
	CFRelease(postScript);
	CFRelease(full);
	CFRelease(family);
	return match;
}

void ChangeCase(UString& text, CFRange range, CaseType type)
{
	if (type == CaseType::None || !range.length) return;

	CFStringRef original = CreateString(UStringView(text).substr(range.location, range.length));
	CFMutableStringRef converted = CFStringCreateMutableCopy(kCFAllocatorDefault, 0, original);

	switch (type)
	{
	case CaseType::Lower:
		CFStringLowercase(converted, nullptr);
		break;

	case CaseType::Upper:
		CFStringUppercase(converted, nullptr);
		break;

	case CaseType::Proper:
		CFStringCapitalize(converted, nullptr);
		break;

	case CaseType::Sentence:
	{
		CFStringLowercase(converted, nullptr);
		bool capitalize = true;
		for (CFIndex i = 0; i < CFStringGetLength(converted); ++i)
		{
			const UniChar ch = CFStringGetCharacterAtIndex(converted, i);
			if (ch == '.' || ch == '!' || ch == '?') capitalize = true;
			if (!capitalize || !CFCharacterSetIsCharacterMember(CFCharacterSetGetPredefined(kCFCharacterSetLetter), ch)) continue;

			CFRange character = CFStringGetRangeOfComposedCharactersAtIndex(converted, i);
			CFStringRef first = CFStringCreateWithSubstring(kCFAllocatorDefault, converted, character);
			CFMutableStringRef upper = CFStringCreateMutableCopy(kCFAllocatorDefault, 0, first);
			CFStringUppercase(upper, nullptr);
			CFStringReplace(converted, character, upper);
			CFRelease(upper);
			CFRelease(first);
			capitalize = false;
		}

		break;
	}

	default:
		break;
	}

	// Inline ranges are UTF-16 offsets into the original string. Keep their lengths stable.
	if (CFStringGetLength(converted) == range.length)
	{
		CFStringGetCharacters(converted, CFRangeMake(0, range.length), (UniChar*)text.data() + range.location);
	}

	CFRelease(converted);
	CFRelease(original);
}

CGFloat GetLeadingSpacing(CTRunRef run)
{
	CGFloat spacing = 0.0;
	CFNumberRef number = (CFNumberRef)CFDictionaryGetValue(CTRunGetAttributes(run), g_LeadingSpacing);
	if (number) CFNumberGetValue(number, kCFNumberCGFloatType, &spacing);
	return spacing;
}

CGRect GetRunBounds(CTRunRef run)
{
	CGPoint position{};
	CTRunGetPositions(run, CFRangeMake(0, 1), &position);
	CGFloat ascent, descent;
	const CGFloat width = CTRunGetTypographicBounds(run, CFRangeMake(0, 0), &ascent, &descent, nullptr);
	return CGRectMake(position.x + GetLeadingSpacing(run), position.y - descent, width, ascent + descent);
}

size_t GetDecorationRects(CTRunRef run, CGPoint origin, CGRect (&rects)[2])
{
	if (!CTRunGetGlyphCount(run)) return 0;

	CFDictionaryRef attributes = CTRunGetAttributes(run);
	CTFontRef font = (CTFontRef)CFDictionaryGetValue(attributes, kCTFontAttributeName);
	if (!font) return 0;

	const CGRect bounds = GetRunBounds(run);
	size_t count = 0;
	if (CFDictionaryContainsKey(attributes, kCTUnderlineStyleAttributeName))
	{
		rects[count++] = CGRectMake(origin.x + bounds.origin.x, origin.y + CTFontGetUnderlinePosition(font), bounds.size.width, CTFontGetUnderlineThickness(font));
	}

	if (CFDictionaryContainsKey(attributes, g_Strikethrough))
	{
		rects[count++] = CGRectMake(origin.x + bounds.origin.x, origin.y + CTFontGetXHeight(font) / 2, bounds.size.width, CTFontGetUnderlineThickness(font));
	}

	return count;
}

void DrawRun(CGContextRef context, CTRunRef run, CGPoint origin, bool decorations = true)
{
	CGContextSetTextPosition(context, origin.x + GetLeadingSpacing(run), origin.y);
	CTRunDraw(run, context, CFRangeMake(0, 0));
	if (decorations)
	{
		CGRect rects[2];
		const size_t count = GetDecorationRects(run, origin, rects);
		if (count) CGContextFillRects(context, rects, count);
	}
}

}  // namespace

TextFormat::~TextFormat()
{
	ClearLayout();
	if (m_TextFormat) CFRelease(m_TextFormat);
}

CTFontRef TextFormat::ResolveFont(CFStringRef name, CGFloat size, int weight, bool italic, bool preferLocal) const
{
	CTFontRef font = preferLocal && m_FontCollection ? m_FontCollection->CreateFont(name, size, weight, italic) : nullptr;
	if (!font)
	{
		// Core Text can return a fallback font for an unknown name.
		font = CTFontCreateWithName(name, size, nullptr);
		if (font && !MatchesFontName(font, name))
		{
			CFRelease(font);
			font = nullptr;
		}

		if (font)
		{
			CFStringRef family = CTFontCopyFamilyName(font);

			// Preserve a specifically named face when no style override was requested.
			if (weight == 400 && !italic && CFStringCompare(family, name, kCFCompareCaseInsensitive) != kCFCompareEqualTo)
			{
				CFRelease(family);
				return font;
			}

			const float normalized = GetWeightValue(weight);
			const int32_t symbolic = italic ? kCTFontItalicTrait : 0;
			CFNumberRef weightValue = CreateNumber(normalized);
			CFNumberRef style = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &symbolic);
			const void* traitKeys[] = { kCTFontWeightTrait, kCTFontSymbolicTrait };
			const void* traitValues[] = { weightValue, style };
			CFDictionaryRef traits = CreateDictionary(traitKeys, traitValues, 2);

			const void* keys[] = { kCTFontFamilyNameAttribute, kCTFontTraitsAttribute };
			const void* values[] = { family, traits };
			CFDictionaryRef attributes = CreateDictionary(keys, values, 2);
			CTFontDescriptorRef descriptor = CTFontDescriptorCreateWithAttributes(attributes);
			CTFontRef styled = CTFontCreateWithFontDescriptor(descriptor, size, nullptr);

			if (styled && MatchesFontName(styled, family))
			{
				CFRelease(font);
				font = styled;
			}
			else if (styled)
			{
				CFRelease(styled);
			}

			CFRelease(descriptor);
			CFRelease(attributes);
			CFRelease(family);
			CFRelease(traits);
			CFRelease(style);
			CFRelease(weightValue);
		}
	}

	if (!font && m_FontCollection) font = m_FontCollection->CreateFont(name, size, weight, italic);
	if (!font) font = CTFontCreateUIFontForLanguage(weight >= 600 ? kCTFontUIFontEmphasizedSystem : kCTFontUIFontSystem, size, nullptr);
	if (!font) return nullptr;

	if (italic && !(CTFontGetSymbolicTraits(font) & kCTFontItalicTrait))
	{
		CTFontRef styled = CTFontCreateCopyWithSymbolicTraits(font, size, nullptr, kCTFontItalicTrait, kCTFontItalicTrait);
		if (!styled)
		{
			// Simulate italic when the font has no italic face.
			CGAffineTransform matrix = CGAffineTransformMake(1, 0, 0.2, 1, 0, 0);
			styled = CTFontCreateCopyWithAttributes(font, 0, &matrix, nullptr);
		}

		if (styled)
		{
			CFRelease(font);
			font = styled;
		}
	}

	return font;
}

void TextFormat::SetProperties(const UChar* fontFamily, FLOAT size, bool bold, bool italic, FontCollection* fontCollection)
{
	ClearLayout();
	if (m_TextFormat) CFRelease(m_TextFormat);
	m_FontCollection = fontCollection;

	const int weight = m_FontWeight;
	m_FontWeight = -1;

	// Convert point sizes to Rainmeter's 96 DPI logical units.
	const CGFloat fontSize = size * (4.0 / 3.0);
	CFStringRef name = CreateString(fontFamily);
	m_TextFormat = ResolveFont(name, fontSize, bold ? 700 : 400, italic);
	CFRelease(name);
	SetFontWeight(weight);
}

void TextFormat::SetFontWeight(int weight)
{
	if (!m_TextFormat || weight < 1 || weight > 999 || weight == m_FontWeight) return;

	CFStringRef family = CTFontCopyFamilyName(m_TextFormat);
	const bool italic = (CTFontGetSymbolicTraits(m_TextFormat) & kCTFontItalicTrait) != 0;
	CTFontRef font = ResolveFont(family, CTFontGetSize(m_TextFormat), weight, italic);
	CFRelease(family);
	if (font)
	{
		CTFontRef weighted = CopyFontWithTrait(font, kCTFontWeightTrait, GetWeightValue(weight));
		if (weighted)
		{
			CFRelease(font);
			font = weighted;
		}

		ClearLayout();
		CFRelease(m_TextFormat);
		m_TextFormat = font;
		m_FontWeight = weight;
	}
}

bool TextFormat::HasCharacter(UINT32 ch) const
{
	if (!m_TextFormat || ch > 0x10ffff) return false;

	CFCharacterSetRef characters = CTFontCopyCharacterSet(m_TextFormat);
	const bool exists = CFCharacterSetIsLongCharacterMember(characters, ch);
	CFRelease(characters);
	return exists;
}

void TextFormat::SetTrimming(bool trim, bool wrap)
{
	m_Trimming = trim;
	m_WordWrap = wrap;
}

void TextFormat::SetHorizontalAlignment(HorizontalAlignment alignment)
{
	if (m_HorizontalAlignment == alignment) return;

	m_HorizontalAlignment = alignment;
	ClearLayout();
}

void TextFormat::SetVerticalAlignment(VerticalAlignment alignment)
{
	m_VerticalAlignment = alignment;
}

void TextFormat::InvalidateDeviceResources()
{
	ClearLayout();
}

void TextFormat::SetInlineRanges(const std::vector<std::vector<TextInlineRange>>& ranges)
{
	const std::vector<TextInlineRange> empty;
	for (size_t i = 0; i < m_InlineOptions.size(); ++i)
	{
		const auto& range = i < ranges.size() ? ranges[i] : empty;
		if (m_InlineOptions[i].ranges == range) continue;

		m_InlineOptions[i].ranges = range;
		ClearLayout();
	}
}

void TextFormat::ApplyCase(UString& text, size_t index, CaseType type) const
{
	for (const auto& range : m_InlineOptions[index].ranges)
	{
		ChangeCase(text, ClampRange(range, text.size()), type);
	}
}

void TextFormat::ApplyInlineFormatting(CFMutableAttributedStringRef attributed) const
{
	const CFIndex length = CFAttributedStringGetLength(attributed);
	for (size_t i = 0; i < m_InlineOptions.size(); ++i)
	{
		const auto& state = m_InlineOptions[i];
		for (size_t r = 0; r < state.ranges.size(); ++r)
		{
			const CFRange range = ClampRange(state.ranges[r], length);
			if (!range.length) continue;

			std::visit([&](const auto& setting)
			{
				using T = std::decay_t<decltype(setting)>;

				if constexpr (std::is_same_v<T, InlineSetting::Color> || std::is_same_v<T, InlineSetting::GradientColor>)
				{
					const EffectRange effect{ i, r };
					CFDataRef data = CFDataCreate(kCFAllocatorDefault, (const UInt8*)&effect, sizeof(effect));
					CFAttributedStringSetAttribute(attributed, range, g_ColorEffect, data);
					CFRelease(data);
				}
				else if constexpr (std::is_same_v<T, InlineSetting::Shadow>)
				{
					CFStringRef key = CreateShadowKey(i);
					CFAttributedStringSetAttribute(attributed, range, key, kCFBooleanTrue);
					CFRelease(key);
				}
				else if constexpr (std::is_same_v<T, InlineSetting::Underline>)
				{
					SetNumber(attributed, range, kCTUnderlineStyleAttributeName, kCTUnderlineStyleSingle);
				}
				else if constexpr (std::is_same_v<T, InlineSetting::Strikethrough>)
				{
					CFAttributedStringSetAttribute(attributed, range, g_Strikethrough, kCFBooleanTrue);
				}
				else if constexpr (std::is_same_v<T, InlineSetting::CharacterSpacing>)
				{
					// Apply spacing to whole composed characters, including combining marks.
					for (CFIndex start = range.location; start < range.location + range.length; )
					{
						const CFRange cluster = CFStringGetRangeOfComposedCharactersAtIndex(CFAttributedStringGetString(attributed), start);
						const CFRange part = CFRangeMake(start, std::min(cluster.location + cluster.length, range.location + range.length) - start);
						const float leading = setting.leading == FLT_MAX ? GetNumber(attributed, start, g_LeadingSpacing) : setting.leading * (4.0f / 3.0f);
						const float trailing = setting.trailing == FLT_MAX ? GetNumber(attributed, start, g_TrailingSpacing) : setting.trailing * (4.0f / 3.0f);
						float spacing = leading + trailing;
						SetNumber(attributed, part, g_LeadingSpacing, leading);
						SetNumber(attributed, part, g_TrailingSpacing, trailing);

						// Measure the natural advance without any previous spacing override.
						if (setting.advanceWidth >= 0.0f)
						{
							CFAttributedStringRef substring = CFAttributedStringCreateWithSubstring(kCFAllocatorDefault, attributed, part);
							CFMutableAttributedStringRef natural = CFAttributedStringCreateMutableCopy(kCFAllocatorDefault, 0, substring);
							CFAttributedStringRemoveAttribute(natural, CFRangeMake(0, part.length), kCTKernAttributeName);
							CTLineRef line = CTLineCreateWithAttributedString(natural);
							spacing = std::max(spacing, setting.advanceWidth * (4.0f / 3.0f) - (float)CTLineGetTypographicBounds(line, nullptr, nullptr, nullptr));
							CFRelease(line);
							CFRelease(natural);
							CFRelease(substring);
						}

						SetNumber(attributed, part, kCTKernAttributeName, spacing);
						start += part.length;
					}
				}
				else if constexpr (!std::is_same_v<T, InlineSetting::Case> && !std::is_same_v<T, InlineSetting::None>)
				{
					for (CFIndex start = range.location; start < range.location + range.length; )
					{
						CFRange effective;
						CTFontRef old = (CTFontRef)CFAttributedStringGetAttribute(attributed, start, kCTFontAttributeName, &effective);
						const CFRange part = CFRangeMake(start, std::min(effective.location + effective.length, range.location + range.length) - start);
						CTFontRef font = nullptr;

						if constexpr (std::is_same_v<T, InlineSetting::Face>)
						{
							CFStringRef name = CreateString(setting.face);
							font = ResolveFont(name, CTFontGetSize(old), GetFontWeight(old), (CTFontGetSymbolicTraits(old) & kCTFontItalicTrait) != 0, true);
							CFRelease(name);
						}
						else if constexpr (std::is_same_v<T, InlineSetting::Italic> || std::is_same_v<T, InlineSetting::Oblique>)
						{
							font = CTFontCreateCopyWithSymbolicTraits(old, 0, nullptr, kCTFontItalicTrait, kCTFontItalicTrait);
							if (!font)
							{
								CGAffineTransform matrix = CGAffineTransformMake(1, 0, 0.2, 1, 0, 0);
								font = CTFontCreateCopyWithAttributes(old, 0, &matrix, nullptr);
							}
						}
						else if constexpr (std::is_same_v<T, InlineSetting::Size>)
						{
							font = CTFontCreateCopyWithAttributes(old, std::max(0.000001f, setting.size * (4.0f / 3.0f)), nullptr, nullptr);
						}
						else if constexpr (std::is_same_v<T, InlineSetting::Stretch>)
						{
							const int stretch = std::clamp((int)setting.stretch, 1, 9);
							const float width = (stretch - 5) / 4.0f;
							font = CopyFontWithTrait(old, kCTFontWidthTrait, width);

							// Fonts without alternate widths still need to honor the requested stretch.
							if (font && CFEqual(old, font) && width != 0.0f)
							{
								CFRelease(font);
								constexpr double scales[] = { 0.5, 0.625, 0.75, 0.875, 1.0, 1.125, 1.25, 1.5, 2.0 };
								CGAffineTransform matrix = CTFontGetMatrix(old);
								matrix.a = scales[stretch - 1];
								font = CTFontCreateCopyWithAttributes(old, 0, &matrix, nullptr);
							}
						}
						else if constexpr (std::is_same_v<T, InlineSetting::Typography>)
						{
							font = CopyFontWithFeature(old, setting);
						}
						else if constexpr (std::is_same_v<T, InlineSetting::Weight>)
						{
							CFStringRef family = CTFontCopyFamilyName(old);
							font = ResolveFont(family, CTFontGetSize(old), (int)setting.weight, (CTFontGetSymbolicTraits(old) & kCTFontItalicTrait) != 0);
							CFRelease(family);
							if (font)
							{
								CTFontRef weighted = CopyFontWithTrait(font, kCTFontWeightTrait, GetWeightValue((int)setting.weight));
								if (weighted)
								{
									CFRelease(font);
									font = weighted;
								}
							}
						}

						if (font)
						{
							CFAttributedStringSetAttribute(attributed, part, kCTFontAttributeName, font);
							CFRelease(font);
						}

						start += part.length;
					}
				}
			}, state.option.setting);
		}
	}
}

void TextFormat::DrawLine(CGContextRef context, const Line& line, const Gfx::Color& color, bool applyInlineFormatting) const
{
	const CGPoint origin = CGContextGetTextPosition(context);
	CFArrayRef runs = CTLineGetGlyphRuns(line.text);
	const CFIndex count = CFArrayGetCount(runs);
	if (m_InlineOptions.empty())
	{
		CTLineDraw(line.text, context);
		return;
	}

	if (applyInlineFormatting)
	{
		for (size_t i = 0; i < m_InlineOptions.size(); ++i)
		{
			const auto* shadow = std::get_if<InlineSetting::Shadow>(&m_InlineOptions[i].option.setting);
			if (!shadow || shadow->color.a <= 0) continue;

			CFStringRef key = CreateShadowKey(i);
			CGColorRef shadowColor = CreateColor(shadow->color);
			CGContextSaveGState(context);
			CGContextBeginTransparencyLayer(context, nullptr);
			CGContextSetRGBFillColor(context, 0, 0, 0, 1);
			CGContextSetShadowWithColor(context,
				CGSizeMake(shadow->offset.x, -shadow->offset.y), std::max(0.0f, shadow->blur), shadowColor);

			for (CFIndex j = 0; j < count; ++j)
			{
				CTRunRef run = (CTRunRef)CFArrayGetValueAtIndex(runs, j);
				if (CFDictionaryContainsKey(CTRunGetAttributes(run), key)) DrawRun(context, run, origin);
			}

			// Remove the source glyphs from the shadow layer before drawing the actual text.
			CGContextSetShadowWithColor(context, CGSizeZero, 0, nullptr);
			CGContextSetBlendMode(context, kCGBlendModeDestinationOut);
			for (CFIndex j = 0; j < count; ++j)
			{
				CTRunRef run = (CTRunRef)CFArrayGetValueAtIndex(runs, j);
				if (CFDictionaryContainsKey(CTRunGetAttributes(run), key)) DrawRun(context, run, origin);
			}

			CGContextEndTransparencyLayer(context);
			CGContextRestoreGState(context);
			CGColorRelease(shadowColor);
			CFRelease(key);
		}
	}

	for (CFIndex i = 0; i < count; ++i)
	{
		CTRunRef run = (CTRunRef)CFArrayGetValueAtIndex(runs, i);
		if (!CTRunGetGlyphCount(run)) continue;

		CFDictionaryRef attributes = CTRunGetAttributes(run);
		CFDataRef data = applyInlineFormatting ? (CFDataRef)CFDictionaryGetValue(attributes, g_ColorEffect) : nullptr;
		const TextInlineSetting* setting = nullptr;
		if (data)
		{
			EffectRange effect;
			CFDataGetBytes(data, CFRangeMake(0, sizeof(effect)), (UInt8*)&effect);
			setting = &m_InlineOptions[effect.option].option.setting;
		}

		const auto* solid = setting ? std::get_if<InlineSetting::Color>(setting) : nullptr;
		const auto* gradient = setting ? std::get_if<InlineSetting::GradientColor>(setting) : nullptr;
		const auto& fill = solid ? solid->color : color;
		CGContextSetRGBFillColor(context, fill.r, fill.g, fill.b, fill.a);
		if (!gradient || gradient->stops.IsEmpty())
		{
			DrawRun(context, run, origin);
			continue;
		}

		// Use one gradient across all glyph runs belonging to the same inline range.
		CGRect bounds = CGRectNull;
		for (CFIndex j = 0; j < count; ++j)
		{
			CTRunRef other = (CTRunRef)CFArrayGetValueAtIndex(runs, j);
			CFDataRef otherData = (CFDataRef)CFDictionaryGetValue(CTRunGetAttributes(other), g_ColorEffect);
			if (otherData && CFEqual(data, otherData) && CTRunGetGlyphCount(other)) bounds = CGRectUnion(bounds, GetRunBounds(other));
		}

		bounds.origin.x += origin.x;
		bounds.origin.y += origin.y;
		std::vector<CGColorRef> colors;
		std::vector<CGFloat> positions;
		auto stops = gradient->stops.m_Stops;
		std::stable_sort(stops.begin(), stops.end(), [](const auto& a, const auto& b) { return a.position < b.position; });
		for (const auto& stop : stops)
		{
			positions.push_back(std::clamp((CGFloat)stop.position, 0.0, 1.0));
			colors.push_back(CreateColor(stop.color));
		}

		CGColorSpaceRef space = CGColorSpaceCreateWithName(gradient->altGamma ? kCGColorSpaceLinearSRGB : kCGColorSpaceSRGB);
		CFArrayRef stopsArray = CFArrayCreate(kCFAllocatorDefault, (const void**)colors.data(), colors.size(), &kCFTypeArrayCallBacks);
		CGGradientRef brush = CGGradientCreateWithColors(space, stopsArray, positions.data());
		CFRelease(stopsArray);
		for (auto stopColor : colors) CGColorRelease(stopColor);
		CGColorSpaceRelease(space);
		if (brush)
		{
			const auto start = Util::FindEdgePoint(-gradient->angle, CGRectGetMinX(bounds), CGRectGetMinY(bounds), CGRectGetMaxX(bounds), CGRectGetMaxY(bounds));
			const auto end = Util::FindEdgePoint(180.0f - gradient->angle, CGRectGetMinX(bounds), CGRectGetMinY(bounds), CGRectGetMaxX(bounds), CGRectGetMaxY(bounds));

			// Use the glyph outlines as the clipping region for the gradient.
			CGContextSaveGState(context);
			CGContextSetTextDrawingMode(context, kCGTextClip);
			DrawRun(context, run, origin, false);
			CGContextDrawLinearGradient(context, brush, CGPointMake(start.x, start.y), CGPointMake(end.x, end.y), kCGGradientDrawsBeforeStartLocation | kCGGradientDrawsAfterEndLocation);
			CGContextRestoreGState(context);

			// Decorations are outside the glyph outlines and need their own clip.
			CGRect rects[2];
			const size_t rectCount = GetDecorationRects(run, origin, rects);
			if (rectCount)
			{
				CGContextSaveGState(context);
				CGContextClipToRects(context, rects, rectCount);
				CGContextDrawLinearGradient(context, brush, CGPointMake(start.x, start.y), CGPointMake(end.x, end.y), kCGGradientDrawsBeforeStartLocation | kCGGradientDrawsAfterEndLocation);
				CGContextRestoreGState(context);
			}

			CGGradientRelease(brush);
		}
		else
		{
			DrawRun(context, run, origin);
		}
	}
}

void TextFormat::ClearLayout()
{
	for (const auto& line : m_Lines) CFRelease(line.text);
	m_Lines.clear();
	m_HasLayout = false;
	m_LayoutSize = {};
}

bool TextFormat::CreateLayout(const UString& text, float maxWidth, float maxHeight, bool wrap, bool trim, bool gdiEmulation)
{
	if (!m_TextFormat) return false;
	if (!wrap && !trim) maxWidth = std::numeric_limits<float>::infinity();
	if (!trim) maxHeight = std::numeric_limits<float>::infinity();

	if (m_HasLayout && m_LastString == text && m_LastWidth == maxWidth && m_LastHeight == maxHeight &&
		m_LastWrap == wrap && m_LastTrim == trim && m_LastGdiEmulation == gdiEmulation) return true;

	ClearLayout();
	m_LastString = text;
	m_LastWidth = maxWidth;
	m_LastHeight = maxHeight;
	m_LastWrap = wrap;
	m_LastTrim = trim;
	m_LastGdiEmulation = gdiEmulation;
	m_HasLayout = true;
	if (text.empty() || maxWidth <= 0 || maxHeight <= 0) return true;

	const void* keys[] = { kCTFontAttributeName, kCTForegroundColorFromContextAttributeName };
	const void* values[] = { m_TextFormat, kCFBooleanTrue };
	CFDictionaryRef attributes = CFDictionaryCreate(kCFAllocatorDefault, keys, values, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

	UString buffer;
	const UString& formatted = ApplyInlineCase(text, buffer);
	CFStringRef string = CreateString(formatted);
	CFMutableAttributedStringRef attributed = CFAttributedStringCreateMutable(kCFAllocatorDefault, 0);
	CFAttributedStringReplaceString(attributed, CFRangeMake(0, 0), string);
	CFAttributedStringSetAttributes(attributed, CFRangeMake(0, formatted.size()), attributes, true);

	// Add the extra character spacing used in GDI emulation.
	if (gdiEmulation) SetNumber(attributed, CFRangeMake(0, formatted.size()), kCTKernAttributeName, (float)CTFontGetSize(m_TextFormat) / 72.0f);
	ApplyInlineFormatting(attributed);
	CTTypesetterRef typesetter = CTTypesetterCreateWithAttributedString(attributed);

	const CFIndex length = (CFIndex)formatted.size();
	const double widthLimit = wrap ? maxWidth : std::numeric_limits<float>::max();
	const auto measureLine = [&](CTLineRef line, CFRange range) -> Line
	{
		CGFloat ascent, descent, leading;
		const float width = (float)(CTLineGetTypographicBounds(line, &ascent, &descent, &leading) - CTLineGetTrailingWhitespaceWidth(line));
		const float height = (float)std::ceil(std::max(ascent + descent + leading, CTFontGetAscent(m_TextFormat) + CTFontGetDescent(m_TextFormat) + CTFontGetLeading(m_TextFormat)));
		return { line, std::max(0.0f, width), (float)std::ceil(ascent), height, range };
	};

	CFIndex consumed = 0;
	float totalHeight = 0.0f;
	for (CFIndex start = 0; start < length; )
	{
		CFIndex count = CTTypesetterSuggestLineBreak(typesetter, start, widthLimit);

		// Guarantee progress when even a single character exceeds the width.
		if (count == 0) count = CTTypesetterSuggestClusterBreak(typesetter, start, widthLimit);
		if (count == 0) count = CFStringGetRangeOfComposedCharactersAtIndex(string, start).length;

		const CFRange range = CFRangeMake(start, count);
		CTLineRef textLine = CTTypesetterCreateLine(typesetter, range);
		const auto line = measureLine(textLine, range);
		if (trim && !m_Lines.empty() && totalHeight + line.height > maxHeight)
		{
			CFRelease(textLine);
			break;
		}

		m_Lines.push_back(line);
		totalHeight += line.height;
		start += count;
		consumed = start;
	}

	// Apply trimming and justification after determining which lines fit.
	for (size_t i = 0; i < m_Lines.size(); ++i)
	{
		auto& line = m_Lines[i];
		const bool last = i + 1 == m_Lines.size();
		const bool hidden = last && consumed < length;
		if (trim && (hidden || line.width > maxWidth))
		{
			CFAttributedStringRef tokenString = CFAttributedStringCreate(kCFAllocatorDefault, CFSTR("…"), attributes);
			CTLineRef token = CTLineCreateWithAttributedString(tokenString);
			CTLineRef candidate = (CTLineRef)CFRetain(line.text);
			if (hidden)
			{
				// Fit as much of the last visible paragraph as possible before its ellipsis.
				const CFIndex start = line.range.location;
				CFIndex end = start;
				while (end < length && formatted[end] != USTR('\n') && formatted[end] != USTR('\r')) ++end;
				CFAttributedStringRef part = CFAttributedStringCreateWithSubstring(kCFAllocatorDefault, attributed, CFRangeMake(start, end - start));
				CFMutableAttributedStringRef combined = CFAttributedStringCreateMutableCopy(kCFAllocatorDefault, 0, part);
				if (end < length) CFAttributedStringReplaceAttributedString(combined, CFRangeMake(end - start, 0), tokenString);
				CFRelease(candidate);
				candidate = CTLineCreateWithAttributedString(combined);
				CFRelease(combined);
				CFRelease(part);
			}

			CTLineRef truncated = CTLineCreateTruncatedLine(candidate, maxWidth, kCTLineTruncationEnd, token);
			if (truncated)
			{
				CFRelease(line.text);
				line = measureLine(truncated, line.range);
			}
			else
			{
				CFRelease(line.text);
				CFAttributedStringRef empty = CFAttributedStringCreate(kCFAllocatorDefault, CFSTR(""), attributes);
				line = measureLine(CTLineCreateWithAttributedString(empty), line.range);
				CFRelease(empty);
			}

			CFRelease(candidate);
			CFRelease(token);
			CFRelease(tokenString);
		}
		else if (wrap && !last && m_HorizontalAlignment == HorizontalAlignment::Justify && formatted[line.range.location + line.range.length - 1] != USTR('\n') && formatted[line.range.location + line.range.length - 1] != USTR('\r'))
		{
			CTLineRef justified = CTLineCreateJustifiedLine(line.text, 1.0, maxWidth);
			if (justified)
			{
				CFRelease(line.text);
				line = measureLine(justified, line.range);
			}
		}

		line.baseline += m_LayoutSize.height;
		m_LayoutSize.width = std::max(m_LayoutSize.width, line.width);
		m_LayoutSize.height += line.height;
	}

	if (m_LayoutSize.width == 0) m_LayoutSize.height = 0;

	CFRelease(typesetter);
	CFRelease(attributed);
	CFRelease(string);
	CFRelease(attributes);
	return true;
}

}  // namespace Gfx
