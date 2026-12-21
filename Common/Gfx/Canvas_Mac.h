// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Types.h"
#include "../String.h"
#include <CoreGraphics/CoreGraphics.h>

namespace Gfx {

class Canvas;
class TextFormat;
class RenderTexture;

class PlatformCanvas
{
public:
	// The caller owns the returned image.
	static CGImageRef CreateImage(const Canvas& canvas);

private:
	friend class Canvas;

	PlatformCanvas() = default;
	~PlatformCanvas() = default;

protected:
	static bool PrepareTextLayout(Canvas& canvas, const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, Gfx::Point& origin, FLOAT& width);
	static CGContextRef CreateBitmapContext(uint32_t width, uint32_t height);

	CGAffineTransform GetAffineTransform() const;

	float GetDpiScale() const { return m_DpiScale; }

	CGContextRef m_Target = nullptr;
	CGContextRef m_WindowTarget = nullptr;
	RenderTexture* m_Texture = nullptr;
	float m_DpiScale = 1.0f;
	bool m_AntiAliasing = true;
	Gfx::Transform m_Transform = Gfx::Transform::Identity();
};

}  // namespace Gfx
