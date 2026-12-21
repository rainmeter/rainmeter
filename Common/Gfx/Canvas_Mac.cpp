// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "Canvas.h"
#include "Bitmap.h"
#include "RenderTexture_Mac.h"
#include "Shape.h"
#include "Util/Geometry.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Gfx {

namespace {

CGRect ToCGRect(const Gfx::Rect& rect)
{
	return CGRectMake(rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top);
}

}  // namespace

Canvas::~Canvas()
{
	ResetTarget();
	if (m_WindowTarget) CGContextRelease(m_WindowTarget);
}

CGContextRef PlatformCanvas::CreateBitmapContext(uint32_t width, uint32_t height)
{
	CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGContextRef target = CGBitmapContextCreate(
		nullptr, width, height, 8, 0, colorSpace,
		(CGBitmapInfo)kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
	CGColorSpaceRelease(colorSpace);
	return target;
}

bool Canvas::Resize(int w, int h)
{
	if (m_IsDrawing || w <= 0 || h <= 0) return false;
	if (m_WindowTarget && w == m_W && h == m_H) return true;

	CGContextRef target = CreateBitmapContext(w, h);
	if (!target) return false;

	if (m_WindowTarget) CGContextRelease(m_WindowTarget);
	m_WindowTarget = m_Target = target;
	m_W = w;
	m_H = h;
	return true;
}

bool Canvas::BeginDraw()
{
	if (!m_Target || m_IsDrawing) return false;

	// Use logical skin coordinates with the origin at the top left.
	CGContextSaveGState(m_Target);
	CGContextTranslateCTM(m_Target, 0, m_H);
	CGContextScaleCTM(m_Target, m_DpiScale, -m_DpiScale);
	m_IsDrawing = true;
	return true;
}

bool Canvas::EndDraw()
{
	if (!m_IsDrawing) return false;

	ResetTarget();
	CGContextRestoreGState(m_Target);
	m_IsDrawing = false;
	return true;
}

CGImageRef PlatformCanvas::CreateImage(const Canvas& canvas)
{
	return canvas.m_Target && !canvas.m_IsDrawing ? CGBitmapContextCreateImage(canvas.m_Target) : nullptr;
}

void Canvas::SetDpiScale(float dpiScale)
{
	if (m_IsDrawing) return;

	m_DpiScale = std::isfinite(dpiScale) && dpiScale > 0.0f ? dpiScale : 1.0f;
}

bool Canvas::IsTransparentPixel(int x, int y)
{
	if (!m_Target || m_IsDrawing || x < 0 || y < 0 || x >= m_W || y >= m_H) return false;

	const auto pixels = (const uint8_t*)CGBitmapContextGetData(m_Target);
	return pixels[y * CGBitmapContextGetBytesPerRow(m_Target) + (size_t)x * 4 + 3] == 0;
}

CGAffineTransform PlatformCanvas::GetAffineTransform() const
{
	return CGAffineTransformMake(m_Transform.m_11, m_Transform.m_12, m_Transform.m_21, m_Transform.m_22, m_Transform.m_Dx, m_Transform.m_Dy);
}

void Canvas::GetTransform(Gfx::Transform* matrix)
{
	*matrix = m_Transform;
}

void Canvas::SetTransform(const Gfx::Transform& transform)
{
	m_Transform = transform;
}

void Canvas::PushClip(const Gfx::Rect& rect)
{
	if (!m_IsDrawing) return;

	CGContextSaveGState(m_Target);
	const auto transform = GetAffineTransform();
	CGPathRef path = CGPathCreateWithRect(ToCGRect(rect), &transform);
	CGContextAddPath(m_Target, path);
	CGContextClip(m_Target);
	CGPathRelease(path);
}

void Canvas::PopClip()
{
	if (m_IsDrawing) CGContextRestoreGState(m_Target);
}

void Canvas::PushOpacityLayer(FLOAT opacity)
{
	if (!m_IsDrawing) return;

	CGContextSaveGState(m_Target);
	CGContextSetAlpha(m_Target, opacity);
	CGContextBeginTransparencyLayer(m_Target, nullptr);
}

void Canvas::PopLayer()
{
	if (!m_IsDrawing) return;

	CGContextEndTransparencyLayer(m_Target);
	CGContextRestoreGState(m_Target);
}

bool Canvas::SetTarget(RenderTexture* texture)
{
	if (!m_IsDrawing || !texture || !texture->m_State->m_Context || (texture->m_State->m_ActiveCanvas && texture->m_State->m_ActiveCanvas != this)) return false;
	if (texture == m_Texture) return true;

	ResetTarget();
	m_Texture = texture;
	texture->m_State->m_ActiveCanvas = this;
	m_Target = texture->m_State->m_Context;
	CGContextSaveGState(m_Target);
	CGContextTranslateCTM(m_Target, 0, CGBitmapContextGetHeight(m_Target));
	CGContextScaleCTM(m_Target, m_DpiScale, -m_DpiScale);
	return true;
}

void Canvas::ResetTarget()
{
	if (!m_Texture) return;

	CGContextRestoreGState(m_Target);

	// Publish the finished texture so it can be drawn as a bitmap.
	m_Texture->m_State->UpdateBitmap(m_Texture->m_Bitmap);
	m_Texture->m_State->m_ActiveCanvas = nullptr;
	m_Texture = nullptr;
	m_Target = m_WindowTarget;
}

bool Canvas::GetAntiAliasing() const
{
	return m_AntiAliasing;
}

void Canvas::SetAntiAliasing(bool enable)
{
	m_AntiAliasing = enable;
}

void Canvas::SetTextAntiAliasing(bool enable)
{
	m_TextAntiAliasing = enable;
}

void Canvas::Clear(const Gfx::Color& color)
{
	if (!m_IsDrawing) return;

	CGContextSaveGState(m_Target);

	// Replace the pixels even when clearing to a transparent color.
	CGContextSetBlendMode(m_Target, kCGBlendModeCopy);
	CGContextSetRGBFillColor(m_Target, color.r, color.g, color.b, color.a);
	CGContextFillRect(m_Target, CGContextGetClipBoundingBox(m_Target));
	CGContextRestoreGState(m_Target);
}

void Canvas::DrawBitmap(Bitmap* bitmap, const Gfx::Rect& dstRect, const Gfx::Rect& srcRect)
{
	if (!m_IsDrawing || !bitmap || !bitmap->m_Image) return;

	const FLOAT srcWidth = srcRect.right - srcRect.left;
	const FLOAT srcHeight = srcRect.bottom - srcRect.top;
	const FLOAT dstWidth = dstRect.right - dstRect.left;
	const FLOAT dstHeight = dstRect.bottom - dstRect.top;
	if (srcWidth <= 0 || srcHeight <= 0 || dstWidth <= 0 || dstHeight <= 0) return;

	CGContextSaveGState(m_Target);
	CGContextConcatCTM(m_Target, GetAffineTransform());
	CGContextSetShouldAntialias(m_Target, m_AntiAliasing);
	CGContextSetInterpolationQuality(m_Target, kCGInterpolationHigh);
	CGContextClipToRect(m_Target, ToCGRect(dstRect));

	// Map the source rectangle to the destination, then flip the image upright.
	CGContextTranslateCTM(m_Target, dstRect.left, dstRect.top);
	CGContextScaleCTM(m_Target, dstWidth / srcWidth, dstHeight / srcHeight);
	CGContextTranslateCTM(m_Target, -srcRect.left, bitmap->GetHeight() - srcRect.top);
	CGContextScaleCTM(m_Target, 1, -1);
	CGContextDrawImage(m_Target, CGRectMake(0, 0, bitmap->GetWidth(), bitmap->GetHeight()), bitmap->m_Image);
	CGContextRestoreGState(m_Target);
}

void Canvas::DrawTiledBitmap(Bitmap* bitmap, const Gfx::Rect& dstRect, const Gfx::Rect&)
{
	if (!m_IsDrawing || !bitmap || !bitmap->GetWidth() || !bitmap->GetHeight()) return;

	const FLOAT width = (FLOAT)bitmap->GetWidth();
	const FLOAT height = (FLOAT)bitmap->GetHeight();

	for (float y = dstRect.top; y < dstRect.bottom; y += height)
	{
		for (float x = dstRect.left; x < dstRect.right; x += width)
		{
			const float w = std::min(width, dstRect.right - x);
			const float h = std::min(height, dstRect.bottom - y);
			DrawBitmap(bitmap, { x, y, x + w, y + h }, { 0, 0, w, h });
		}
	}
}

void Canvas::DrawMaskedBitmap(Bitmap* bitmap, Bitmap* maskBitmap, const Gfx::Rect& dstRect, const Gfx::Rect& srcRect, const Gfx::Rect& srcRect2)
{
	if (!m_IsDrawing || !bitmap || !maskBitmap || !bitmap->HasDeviceResources() || !maskBitmap->HasDeviceResources()) return;
	if (dstRect.right <= dstRect.left || dstRect.bottom <= dstRect.top) return;

	PushClip(dstRect);
	CGContextSaveGState(m_Target);
	CGContextBeginTransparencyLayer(m_Target, nullptr);
	DrawBitmap(bitmap, dstRect, srcRect2);
	CGContextSetBlendMode(m_Target, kCGBlendModeDestinationIn);

	// A separate layer also applies transparent pixels outside the mask image.
	CGContextBeginTransparencyLayer(m_Target, nullptr);
	DrawBitmap(maskBitmap, dstRect, srcRect);
	CGContextEndTransparencyLayer(m_Target);
	CGContextEndTransparencyLayer(m_Target);
	CGContextRestoreGState(m_Target);
	PopClip();
}

void Canvas::DrawMaskedTexture(RenderTexture& content, RenderTexture& mask, const Gfx::Point& logicalPosition)
{
	auto* bitmap = content.GetBitmap();
	auto* maskBitmap = mask.GetBitmap();
	const float width = (float)std::min(bitmap->GetWidth(), maskBitmap->GetWidth());
	const float height = (float)std::min(bitmap->GetHeight(), maskBitmap->GetHeight());
	const float x = SnapToPixel(logicalPosition.x);
	const float y = SnapToPixel(logicalPosition.y);
	const Gfx::Rect source{ 0, 0, width, height };
	DrawMaskedBitmap(bitmap, maskBitmap, { x, y, x + width / m_DpiScale, y + height / m_DpiScale }, source, source);
}

void Canvas::DrawGeometry(Shape& shape, int x, int y)
{
	if (!m_IsDrawing || !shape.IsShapeDefined()) return;

	const auto matrix = shape.GetShapeMatrix();
	const auto bounds = shape.GetBounds(false);
	CGContextSaveGState(m_Target);
	CGContextConcatCTM(m_Target, GetAffineTransform());
	CGContextTranslateCTM(m_Target, x, y);
	CGContextSetShouldAntialias(m_Target, m_AntiAliasing);

	if (shape.GetStrokeWidth() > 0 && shape.m_StrokeTransform == StrokeTransform::Fixed)
	{
		CGContextSaveGState(m_Target);
		CGContextConcatCTM(m_Target, matrix);
		shape.Paint(m_Target, shape.m_Geometry.get(), shape.m_Fill, shape.m_FillMode == FillMode::Alternate, bounds);
		CGContextRestoreGState(m_Target);

		// Transform the path before widening it to keep the stroke width fixed.
		auto stroke = shape.CreateStrokePath(&matrix);
		const Shape::BrushData defaultStroke{ Gfx::Color(Gfx::Color::Black) };
		shape.Paint(m_Target, stroke.get(), shape.m_StrokeData ? shape.m_StrokeData->fill : defaultStroke, false, bounds, &matrix);
	}
	else
	{
		CGContextConcatCTM(m_Target, matrix);
		shape.Paint(m_Target, shape.m_Geometry.get(), shape.m_Fill, shape.m_FillMode == FillMode::Alternate, bounds);
		auto stroke = shape.CreateStrokePath(nullptr);
		const Shape::BrushData defaultStroke{ Gfx::Color(Gfx::Color::Black) };
		shape.Paint(m_Target, stroke.get(), shape.m_StrokeData ? shape.m_StrokeData->fill : defaultStroke, false, bounds);
	}

	CGContextRestoreGState(m_Target);
}

void Canvas::FillRectangle(const Gfx::Rect& rect, const Gfx::Color& color)
{
	if (!m_IsDrawing) return;

	CGContextSaveGState(m_Target);
	CGContextConcatCTM(m_Target, GetAffineTransform());
	CGContextSetShouldAntialias(m_Target, m_AntiAliasing);
	CGContextSetRGBFillColor(m_Target, color.r, color.g, color.b, color.a);
	CGContextFillRect(m_Target, ToCGRect(rect));
	CGContextRestoreGState(m_Target);
}

void Canvas::FillGradientRectangle(const Gfx::Rect& rect, const Gfx::Color& color1, const Gfx::Color& color2, const FLOAT& angle)
{
	if (!m_IsDrawing || rect.right <= rect.left || rect.bottom <= rect.top) return;

	const auto start = Util::FindEdgePoint(angle + 180.0f, rect.left, rect.top, rect.right, rect.bottom);
	const auto end = Util::FindEdgePoint(angle, rect.left, rect.top, rect.right, rect.bottom);
	const CGFloat components[] = { color1.r, color1.g, color1.b, color1.a, color2.r, color2.g, color2.b, color2.a };
	CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGGradientRef gradient = CGGradientCreateWithColorComponents(colorSpace, components, nullptr, 2);
	CGColorSpaceRelease(colorSpace);
	if (!gradient) return;

	CGContextSaveGState(m_Target);
	CGContextConcatCTM(m_Target, GetAffineTransform());
	CGContextSetShouldAntialias(m_Target, m_AntiAliasing);
	CGContextClipToRect(m_Target, ToCGRect(rect));
	CGContextDrawLinearGradient(m_Target, gradient, CGPointMake(start.x, start.y), CGPointMake(end.x, end.y), kCGGradientDrawsBeforeStartLocation | kCGGradientDrawsAfterEndLocation);
	CGContextRestoreGState(m_Target);
	CGGradientRelease(gradient);
}

void Canvas::DrawLine(const Gfx::Color& color, FLOAT x1, FLOAT y1, FLOAT x2, FLOAT y2, FLOAT strokeWidth)
{
	if (!m_IsDrawing) return;

	CGContextSaveGState(m_Target);
	CGContextConcatCTM(m_Target, GetAffineTransform());
	CGContextSetShouldAntialias(m_Target, m_AntiAliasing);
	CGContextSetRGBStrokeColor(m_Target, color.r, color.g, color.b, color.a);
	CGContextSetLineWidth(m_Target, strokeWidth);
	CGContextMoveToPoint(m_Target, x1, y1);
	CGContextAddLineToPoint(m_Target, x2, y2);
	CGContextStrokePath(m_Target);
	CGContextRestoreGState(m_Target);
}

bool Canvas::MeasureTextW(const UString& srcStr, TextFormat& format, Gfx::Size& size)
{
	if (!format.CreateLayout(srcStr, 0, 0, false, false, !m_AccurateText)) return false;

	size = format.m_LayoutSize;
	if (size.width > 0)
	{
		if (!m_AccurateText)
		{
			// Include the extra padding used by legacy text measurement.
			const float fontSize = (float)CTFontGetSize(format.m_TextFormat);
			size.width += fontSize / 3.0f;
			size.height += std::max(0.0f, fontSize / 8.0f - (float)CTFontGetLeading(format.m_TextFormat));
		}
		else
		{
			size.width = std::ceil(size.width);
		}
	}

	return true;
}

bool Canvas::MeasureTextLinesW(const UString& srcStr, TextFormat& format, Gfx::Size& size, UINT32& lines)
{
	if (!format.IsInitialized()) return false;

	const float padding = m_AccurateText ? 0.0f : (float)CTFontGetSize(format.m_TextFormat) / 3.0f;
	if (!format.CreateLayout(srcStr, std::max(0.0f, size.width - padding), 0, true, false, !m_AccurateText)) return false;

	size = format.m_LayoutSize;
	if (size.width > 0)
	{
		size.width = std::ceil(size.width + padding);
		if (!m_AccurateText) size.height += std::max(0.0f, (float)CTFontGetSize(format.m_TextFormat) / 8.0f - (float)CTFontGetLeading(format.m_TextFormat));
	}

	lines = size.height > 0 ? (uint32_t)format.m_Lines.size() : 0;
	return true;
}

bool PlatformCanvas::PrepareTextLayout(Canvas& canvas, const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, Gfx::Point& origin, FLOAT& width)
{
	if (!format.IsInitialized()) return false;

	const float padding = canvas.m_AccurateText ? 0.0f : (float)CTFontGetSize(format.m_TextFormat) / 6.0f;
	width = std::max(0.0f, rect.right - rect.left - 2 * padding);
	const FLOAT height = rect.bottom - rect.top;
	const bool wrap = format.m_WordWrap || format.m_Trimming || format.m_HorizontalAlignment == HorizontalAlignment::Justify;
	if (!format.CreateLayout(srcStr, width, height, wrap, format.m_Trimming, !canvas.m_AccurateText)) return false;

	origin = Gfx::Point(rect.left + padding, rect.top);
	switch (format.GetVerticalAlignment())
	{
	case VerticalAlignment::Center:
		origin.y += (height - format.m_LayoutSize.height) / 2;
		break;

	case VerticalAlignment::Bottom:
		origin.y += height - format.m_LayoutSize.height;
		break;

	default:
		break;
	}

	return true;
}

namespace {

FLOAT GetLineX(const PlatformTextFormat::Line& line, FLOAT width, HorizontalAlignment alignment)
{
	switch (alignment)
	{
	case HorizontalAlignment::Center: return (width - line.width) / 2;
	case HorizontalAlignment::Right: return width - line.width;
	default: return 0;
	}
}

UINT32 GetLineEnd(const UString& text, const PlatformTextFormat::Line& line)
{
	UINT32 end = std::min((UINT32)(line.range.location + line.range.length), (UINT32)text.length());
	while (end > line.range.location && (text[end - 1] == USTR('\n') || text[end - 1] == USTR('\r'))) --end;
	return end;
}

bool EndsWithLineBreak(const UString& text)
{
	return !text.empty() && (text.back() == USTR('\n') || text.back() == USTR('\r'));
}

CFRange GetCluster(const UString& text, UINT32 index)
{
	CFStringRef string = CFStringCreateWithCharactersNoCopy(kCFAllocatorDefault, (const UniChar*)text.data(), text.length(), kCFAllocatorNull);
	const CFRange range = CFStringGetRangeOfComposedCharactersAtIndex(string, index);
	CFRelease(string);
	return range;
}

// Select the logical edge when a bidi boundary has two visual positions.
FLOAT GetCaretX(CTLineRef line, CFIndex index, bool trailing)
{
	CGFloat secondary;
	const CGFloat primary = CTLineGetOffsetForStringIndex(line, index, &secondary);
	if (primary == secondary) return (FLOAT)primary;

	__block FLOAT x = (FLOAT)primary;
	CTLineEnumerateCaretOffsets(line, ^(double offset, CFIndex charIndex, bool leadingEdge, bool* stop)
	{
		if (leadingEdge == !trailing && charIndex + (leadingEdge ? 0 : 1) == index)
		{
			x = (FLOAT)offset;
			*stop = true;
		}
	});
	return x;
}

}  // namespace

bool Canvas::HitTestTextPoint(const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, const Gfx::Point& point, UINT32& caretIndex, bool& isTrailing)
{
	Gfx::Point origin;
	FLOAT width;
	if (!PrepareTextLayout(*this, srcStr, format, rect, origin, width)) return false;

	caretIndex = 0;
	isTrailing = false;
	FLOAT top = origin.y;
	for (const auto& line : format.m_Lines)
	{
		const bool last = &line == &format.m_Lines.back();
		if (point.y < top + line.height || (last && !EndsWithLineBreak(srcStr)))
		{
			const FLOAT x = point.x - origin.x - GetLineX(line, width, format.GetHorizontalAlignment());
			const UINT32 start = (UINT32)line.range.location;
			const UINT32 end = GetLineEnd(srcStr, line);
			__block UINT32 nearest = start;
			__block bool trailing = false;
			__block FLOAT distance = std::numeric_limits<FLOAT>::infinity();
			CFStringRef string = CFStringCreateWithCharactersNoCopy(kCFAllocatorDefault, (const UniChar*)srcStr.data(), srcStr.length(), kCFAllocatorNull);
			CTLineEnumerateCaretOffsets(line.text, ^(double offset, CFIndex charIndex, bool leadingEdge, bool* stop)
			{
				const UINT32 index = (UINT32)(charIndex + (leadingEdge ? 0 : 1));
				if (index < start || index > end) return;
				if (index > start && index < end && CFStringGetRangeOfComposedCharactersAtIndex(string, index).location != index) return;

				const FLOAT delta = (FLOAT)std::abs(x - offset);
				if (delta >= distance) return;
				distance = delta;
				nearest = index;
				trailing = !leadingEdge;
			});
			CFRelease(string);
			caretIndex = nearest;
			isTrailing = trailing;

			return true;
		}

		top += line.height;
	}

	caretIndex = (UINT32)srcStr.length();
	return true;
}

bool Canvas::GetCaretRect(const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, UINT32 caretIndex, bool trailing, FLOAT width, Gfx::Rect& caretRect)
{
	Gfx::Point origin;
	FLOAT layoutWidth;
	if (!PrepareTextLayout(*this, srcStr, format, rect, origin, layoutWidth)) return false;

	caretIndex = std::min(caretIndex, (UINT32)srcStr.length());
	const bool afterBreak = caretIndex > 0 && (srcStr[caretIndex - 1] == USTR('\n') || srcStr[caretIndex - 1] == USTR('\r'));
	if (afterBreak) trailing = false;

	FLOAT top = origin.y;
	for (const auto& line : format.m_Lines)
	{
		const UINT32 end = (UINT32)(line.range.location + line.range.length);
		const bool last = &line == &format.m_Lines.back();
		if (caretIndex < end || (caretIndex == end && trailing) || (last && !afterBreak))
		{
			const UINT32 index = std::min(caretIndex, GetLineEnd(srcStr, line));
			const FLOAT x = origin.x + GetLineX(line, layoutWidth, format.GetHorizontalAlignment()) + GetCaretX(line.text, index, trailing);
			caretRect = Gfx::Rect(x, top, x + width, top + line.height);
			return true;
		}

		top += line.height;
	}

	// Core Text has no line for an empty string or after the final newline.
	FLOAT x = origin.x;
	if (format.GetHorizontalAlignment() == HorizontalAlignment::Center) x += layoutWidth / 2;
	if (format.GetHorizontalAlignment() == HorizontalAlignment::Right) x += layoutWidth;
	const FLOAT height = (FLOAT)std::ceil(CTFontGetAscent(format.m_TextFormat) + CTFontGetDescent(format.m_TextFormat) + CTFontGetLeading(format.m_TextFormat));
	if (format.m_Lines.empty())
	{
		if (format.GetVerticalAlignment() == VerticalAlignment::Center) top -= height / 2;
		if (format.GetVerticalAlignment() == VerticalAlignment::Bottom) top -= height;
	}

	caretRect = Gfx::Rect(x, top, x + width, top + height);
	return true;
}

bool Canvas::GetAdjacentCaretIndex(const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, UINT32 caretIndex, bool forward, UINT32& adjacentIndex)
{
	Gfx::Point origin;
	FLOAT width;
	if (!PrepareTextLayout(*this, srcStr, format, rect, origin, width)) return false;

	caretIndex = std::min(caretIndex, (UINT32)srcStr.length());
	adjacentIndex = caretIndex;
	if (forward ? caretIndex == srcStr.length() : caretIndex == 0) return true;

	const CFRange cluster = GetCluster(srcStr, forward ? caretIndex : caretIndex - 1);
	adjacentIndex = (UINT32)(forward ? cluster.location + cluster.length : cluster.location);
	return true;
}

bool Canvas::GetLineRange(const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, UINT32 caretIndex, UINT32& lineStart, UINT32& lineEnd)
{
	Gfx::Point origin;
	FLOAT width;
	if (!PrepareTextLayout(*this, srcStr, format, rect, origin, width)) return false;

	caretIndex = std::min(caretIndex, (UINT32)srcStr.length());
	for (const auto& line : format.m_Lines)
	{
		const UINT32 end = (UINT32)(line.range.location + line.range.length);
		if (caretIndex < end || (&line == &format.m_Lines.back() && !EndsWithLineBreak(srcStr)))
		{
			lineStart = (UINT32)line.range.location;
			lineEnd = GetLineEnd(srcStr, line);
			return true;
		}
	}

	lineStart = lineEnd = (UINT32)srcStr.length();
	return true;
}

bool Canvas::GetTextRangeRects(const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, UINT32 start, UINT32 length, std::vector<Gfx::Rect>& rects)
{
	rects.clear();
	if (!length) return true;

	Gfx::Point origin;
	FLOAT width;
	if (!PrepareTextLayout(*this, srcStr, format, rect, origin, width)) return false;

	start = std::min(start, (UINT32)srcStr.length());
	const UINT32 end = start + std::min(length, (UINT32)srcStr.length() - start);
	FLOAT top = origin.y;
	for (const auto& line : format.m_Lines)
	{
		const FLOAT x = origin.x + GetLineX(line, width, format.GetHorizontalAlignment());
		CFArrayRef runs = CTLineGetGlyphRuns(line.text);
		for (CFIndex i = 0; i < CFArrayGetCount(runs); ++i)
		{
			CTRunRef run = (CTRunRef)CFArrayGetValueAtIndex(runs, i);
			const CFRange range = CTRunGetStringRange(run);
			const CFIndex first = std::max({ (CFIndex)start, range.location, line.range.location });
			const CFIndex last = std::min((CFIndex)std::min(end, GetLineEnd(srcStr, line)), range.location + range.length);
			if (first >= last) continue;

			const FLOAT a = x + GetCaretX(line.text, first, false);
			const FLOAT b = x + GetCaretX(line.text, last, true);
			if (a != b) rects.emplace_back(std::min(a, b), top, std::max(a, b), top + line.height);
		}

		top += line.height;
	}

	return true;
}

void Canvas::DrawTextW(const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, const Gfx::Color& color, bool applyInlineFormatting)
{
	if (!m_IsDrawing) return;

	Gfx::Point origin;
	FLOAT width;
	if (!PrepareTextLayout(*this, srcStr, format, rect, origin, width)) return;

	CGContextSaveGState(m_Target);
	CGContextConcatCTM(m_Target, GetAffineTransform());
	if (format.m_Trimming) CGContextClipToRect(m_Target, ToCGRect(rect));
	CGContextSetShouldAntialias(m_Target, m_TextAntiAliasing);
	CGContextSetShouldSmoothFonts(m_Target, false);
	CGContextSetRGBFillColor(m_Target, color.r, color.g, color.b, color.a);
	CGContextSetTextMatrix(m_Target, CGAffineTransformIdentity);

	// Core Text draws glyphs in a coordinate system where Y increases upwards.
	CGContextTranslateCTM(m_Target, origin.x, origin.y);
	CGContextScaleCTM(m_Target, 1, -1);

	for (const auto& line : format.m_Lines)
	{
		CGContextSetTextPosition(m_Target, GetLineX(line, width, format.GetHorizontalAlignment()), -line.baseline);
		format.DrawLine(m_Target, line, color, applyInlineFormatting);
	}

	CGContextRestoreGState(m_Target);
}

}  // namespace Gfx
