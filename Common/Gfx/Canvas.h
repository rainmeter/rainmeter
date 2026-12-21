// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Types.h"
#include "TextFormat.h"
#include "FontCollection.h"
#include "../String.h"

#ifdef _WIN32
#include "Canvas_Win.h"
#include "Shape.h"
#else
#include "Canvas_Mac.h"
#endif  // _WIN32

namespace Gfx {

class Bitmap;
class RenderTexture;
class Shape;
class Svg;

namespace Util {
class EffectStream;
class BitmapLoader;
}

// Draws graphics and text.
class Canvas : private PlatformCanvas
{
public:
	Canvas();
	~Canvas();

	static bool EnumerateInstalledFontFamilies(UINT32& familyCount, UString& families);

	int GetW() const { return m_W; }
	int GetH() const { return m_H; }

	void SetAccurateText(bool option) { m_AccurateText = option; }
	bool IsAccurateText() const { return m_AccurateText; }

	void SetDpiScale(float dpiScale);
	FLOAT SnapToPixel(FLOAT value) const;

	// Resize the draw area of the Canvas. This function must not be called if BeginDraw() has been
	// called and has not yet been matched by a correspoding call to EndDraw.
	bool Resize(int w, int h);

	bool BeginDraw();
	bool EndDraw();

	FontCollection* CreateFontCollection() { return new FontCollection(); }
	TextFormat* CreateTextFormat() { return new TextFormat(); }

	bool IsTransparentPixel(int x, int y);

	bool IsDrawing() { return m_IsDrawing; }

	void GetTransform(Gfx::Transform* matrix);
	void SetTransform(const Gfx::Transform& transform);
	void ResetTransform();
	void PushOpacityLayer(FLOAT opacity);
	void PopLayer();

	// Clips drawing to |rect| until the matching PopClip().
	void PushClip(const Gfx::Rect& rect);
	void PopClip();

	bool SetTarget(Gfx::RenderTexture* texture);
	void ResetTarget();

	bool GetAntiAliasing() const;

	void SetAntiAliasing(bool enable);
	void SetTextAntiAliasing(bool enable);

	void Clear(const Gfx::Color& color = Gfx::Color{});

	void DrawTextW(const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, const Gfx::Color& color, bool applyInlineFormatting = false);
	bool MeasureTextW(const UString& srcStr, TextFormat& format, Gfx::Size& size);
	bool MeasureTextLinesW(const UString& srcStr, TextFormat& format, Gfx::Size& size, UINT32& lines);

	// Caret hit-testing. These reuse the text layout and the draw origin that DrawTextW() would
	// use for the same |srcStr|, |format| and |rect|, so the results line up exactly with the
	// rendered glyphs. Call them with the same arguments (and the same trimming/anti-aliasing
	// state) that were used to draw the text.

	// Returns the caret index nearest to |point|. The index is always a cluster boundary, so
	// surrogate pairs and combining marks are never split. |isTrailing| reports which side of the
	// index the hit fell on; it only matters where the two are visually apart, which is at a
	// boundary between text of opposing direction. See GetCaretRect().
	bool HitTestTextPoint(const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, const Gfx::Point& point, UINT32& caretIndex, bool& isTrailing);

	// Returns the rect the caret occupies at |caretIndex|, widened to |width|. A single index maps
	// to two visual positions where text of opposing direction meets, so |trailing| picks between
	// them: it selects the position adjacent to the text before |caretIndex| rather than after it.
	// Callers should set it from the direction the caret arrived from.
	bool GetCaretRect(const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, UINT32 caretIndex, bool trailing, FLOAT width, Gfx::Rect& caretRect);

	// Returns the caret index one cluster after (or before) |caretIndex|. Stepping by cluster
	// rather than by code unit is what keeps a caret out of the middle of a surrogate pair or of a
	// base character and its combining marks.
	bool GetAdjacentCaretIndex(const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, UINT32 caretIndex, bool forward, UINT32& adjacentIndex);

	// Returns the range of the line |caretIndex| sits on, excluding its newline.
	bool GetLineRange(const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, UINT32 caretIndex, UINT32& lineStart, UINT32& lineEnd);

	// Returns the rects covering [|start|, |start| + |length|), which may be disjoint on a line containing bidirectional text.
	bool GetTextRangeRects(const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, UINT32 start, UINT32 length, std::vector<Gfx::Rect>& rects);


	void DrawBitmap(Bitmap* bitmap, const Gfx::Rect& dstRect, const Gfx::Rect& srcRect);
	void DrawTiledBitmap(Bitmap* bitmap, const Gfx::Rect& dstRect, const Gfx::Rect& srcRect);
	void DrawMaskedTexture(RenderTexture& content, RenderTexture& mask, const Gfx::Point& logicalPosition);
	void DrawMaskedBitmap(Bitmap* bitmap, Bitmap* maskBitmap, const Gfx::Rect& dstRect,
		const Gfx::Rect& srcRect, const Gfx::Rect& srcRect2);

	void FillRectangle(const Gfx::Rect& rect, const Gfx::Color& color);
	void FillGradientRectangle(const Gfx::Rect& rect, const Gfx::Color& color1, const Gfx::Color& color2, const FLOAT& angle);

	void DrawLine(const Gfx::Color& color, FLOAT x1, FLOAT y1, FLOAT x2, FLOAT y2, FLOAT strokeWidth = 1.0f);

	void DrawGeometry(Shape& shape, int x, int y);

private:
	friend class PlatformCanvas;
	friend class Bitmap;
	friend struct PlatformBitmap;
	friend class Svg;
	friend class RenderTexture;
	friend class FontCollection;
	friend class TextFormat;
	friend class Shape;
	friend class Util::BitmapLoader;
	friend class Util::EffectStream;

	Canvas(const Canvas& other) = delete;
	Canvas& operator=(Canvas other) = delete;

	int m_W = 0;
	int m_H = 0;
	bool m_IsDrawing = false;
	bool m_TextAntiAliasing = false;

	// GDI+, by default, includes padding around the string and also has a larger character spacing
	// compared to DirectWrite. In order to minimize differences between the text renderers,
	// an option is provided to enable accurate (typographic) text rendering. If set to |true|,
	// it is expected that there is no padding around the text and that the output is similar to
	// the default DirectWrite output. Otherwise, the expected result should be similar to that of
	// non-typographic GDI+.
	bool m_AccurateText = true;
};

}  // namespace Gfx
