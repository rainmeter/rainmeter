// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Types.h"
#include "TextInlineOption.h"
#include "../String.h"
#include <vector>

#ifdef _WIN32
#include "TextFormat_Win.h"
#else
#include "TextFormat_Mac.h"
#endif  // _WIN32

namespace Gfx {

class FontCollection;

enum class HorizontalAlignment : BYTE
{
	Left,
	Center,
	Right,
	Justify
};

enum class VerticalAlignment : BYTE
{
	Top,
	Center,
	Bottom
};

// Provides text formatting.
class TextFormat final : private PlatformTextFormat
{
public:
	TextFormat();
	~TextFormat();

	TextFormat(const TextFormat& other) = delete;
	TextFormat& operator=(TextFormat other) = delete;

	bool IsInitialized() const { return m_TextFormat != nullptr; }

	void InvalidateDeviceResources();

	void SetProperties(const UChar* fontFamily, FLOAT size, bool bold, bool italic, FontCollection* fontCollection);

	void SetFontWeight(int weight);

	// |true| when the font this format resolved to can draw |ch| itself. Says nothing about what
	// DirectWrite would fall back to for it, which is the point: a caller choosing between
	// characters it could draw wants the one that does not send the run to another font.
	bool HasCharacter(UINT32 ch) const;

	// |trim| replaces the text that does not fit with an ellipsis, and |wrap| breaks the lines to
	// the layout width rather than letting them run past it. Trimmed text is always wrapped, but
	// wrapped text need not be trimmed: an editable meter wraps to its box and scrolls to the text
	// that does not fit, rather than cutting it short with an ellipsis it could not scroll past.
	void SetTrimming(bool trim, bool wrap);

	void SetHorizontalAlignment(HorizontalAlignment alignment);
	HorizontalAlignment GetHorizontalAlignment() const { return m_HorizontalAlignment; }

	void SetVerticalAlignment(VerticalAlignment alignment);
	VerticalAlignment GetVerticalAlignment() const { return m_VerticalAlignment; }

	// Return |true| when the options have changed.
	bool SetInlineOptions(const std::vector<TextInlineOption>& options);
	void SetInlineRanges(const std::vector<std::vector<TextInlineRange>>& ranges);

	size_t GetInlineOptionCount() const { return m_InlineOptions.size(); }
	const UString& GetInlinePattern(size_t index) const { return m_InlineOptions[index].option.pattern; }

private:
	friend class Canvas;
	friend class PlatformCanvas;

	HorizontalAlignment m_HorizontalAlignment = HorizontalAlignment::Left;
	VerticalAlignment m_VerticalAlignment = VerticalAlignment::Top;
	int m_FontWeight = -1;
	bool m_Trimming = false;
	bool m_WordWrap = false;
	UString m_LastString;
	FontCollection* m_FontCollection = nullptr;

	// Returns |srcStr| as-is unless an inline case option applies, in which case the transformed
	// text is built in |buffer| and that is returned instead. The returned reference is only valid
	// for as long as both |srcStr| and |buffer| are.
	const UString& ApplyInlineCase(const UString& srcStr, UString& buffer) const;
	void ApplyCase(UString& text, size_t index, CaseType type) const;

#ifdef _WIN32
	friend class Common_Gfx_TextFormat_Test;

	void Dispose();

	Microsoft::WRL::ComPtr<IDWriteFont> ResolveFont() const;

	// Enables word wrapping if the last SetTrimming() or justified alignment requires it.
	void UpdateWordWrapping();

	// Creates a new DirectWrite text layout if |str| has changed since last call. Since creating
	// the layout is costly, it is more efficient to keep reusing the text layout until the text
	// changes. Returns true if the layout is valid for use.
	bool CreateLayout(ID2D1DeviceContext* target, const UString& srcStr, float maxW, float maxH, bool gdiEmulation);

	DWRITE_TEXT_METRICS GetMetrics(UStringView str, bool gdiEmulation, float maxWidth = 10000.0f);

	// DirectWrite puts the font's line gap in every line it reports, and GetMetrics() takes it back
	// off a single-line string for GDI+ compatibility. Anything drawn to match the height of the
	// text - the caret, or the highlight behind a selection - has to take it off as well.
	float GetLineGapAdjustment(UStringView str) const;

	// Applies the options that are part of the layout. The rest are drawn (color, gradient and
	// shadow) or change the text itself (case), and are applied through the functions below.
	void ApplyInlineFormatting(IDWriteTextLayout* layout);

	// These two reach for a font collection and the DirectWrite factory, which is why they are not
	// free functions like the rest of the layout options.
	void ApplyInlineFace(IDWriteTextLayout* layout, const std::vector<DWRITE_TEXT_RANGE>& ranges, const InlineSetting::Face& setting) const;
	void ApplyInlineTypography(IDWriteTextLayout* layout, const std::vector<DWRITE_TEXT_RANGE>& ranges, const InlineSetting::Typography& setting) const;
	void ApplyInlineColoring(ID2D1DeviceContext* target, const Gfx::Point* point);

	void ApplyInlineShadow(ID2D1DeviceContext* target, ID2D1SolidColorBrush* solidBrush, const UINT32 strLen, const Gfx::Rect& drawRect);
	void ResetGradientPosition(const Gfx::Point* point);
	void ResetInlineColoring(ID2D1SolidColorBrush* solidColor, const UINT32 strLen);
#else
	void ClearLayout();
	bool CreateLayout(const UString& text, float maxWidth, float maxHeight, bool wrap, bool trim, bool gdiEmulation);
	void ApplyInlineFormatting(CFMutableAttributedStringRef attributed) const;
	CTFontRef ResolveFont(CFStringRef name, CGFloat size, int weight, bool italic, bool preferLocal = false) const;
	void DrawLine(CGContextRef context, const Line& line, const Gfx::Color& color, bool applyInlineFormatting) const;
#endif  // _WIN32
};

}  // namespace Gfx
