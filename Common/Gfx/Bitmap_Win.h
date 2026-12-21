// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Types.h"
#include <d2d1_1.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <vector>

namespace Gfx {

class BitmapSegment
{
public:
	BitmapSegment(Microsoft::WRL::ComPtr<ID2D1Bitmap1>& bitmap, UINT x, UINT y, UINT width, UINT height);
	BitmapSegment(Microsoft::WRL::ComPtr<ID2D1Bitmap1>& bitmap, D2D1_RECT_U& rect);
	BitmapSegment(Microsoft::WRL::ComPtr<ID2D1Bitmap1>& bitmap, WICRect& rect);
	~BitmapSegment() { }

	UINT GetX() { return m_X; }
	UINT GetY() { return m_Y; }
	UINT GetWidth() { return m_Width; }
	UINT GetHeight() { return m_Height; }

	Gfx::Rect GetRect() { return Gfx::Rect((FLOAT)m_X, (FLOAT)m_Y, (FLOAT)m_Width, (FLOAT)m_Height); }

	ID2D1Bitmap1* GetBitmap() { return m_Bitmap.Get(); }

private:
	BitmapSegment() = delete;

	UINT m_X;
	UINT m_Y;
	UINT m_Width;
	UINT m_Height;

	Microsoft::WRL::ComPtr<ID2D1Bitmap1> m_Bitmap;
};

class Canvas;
class Bitmap;

struct PlatformBitmap
{
	static void AddSegment(Bitmap& owner, Microsoft::WRL::ComPtr<ID2D1Bitmap1>& bitmap, UINT x, UINT y, UINT width, UINT height);
	static void AddSegment(Bitmap& owner, Microsoft::WRL::ComPtr<ID2D1Bitmap1>& bitmap, D2D1_RECT_U& rect);
	static void AddSegment(Bitmap& owner, Microsoft::WRL::ComPtr<ID2D1Bitmap1>& bitmap, WICRect& rect);

	static void SetSize(Bitmap& owner, UINT width, UINT height);

	UINT GetWidth() const { return m_Width; }
	UINT GetHeight() const { return m_Height; }
	bool HasDeviceResources() const { return !m_Segments.empty(); }

	static bool BuildAlphaMask(Bitmap& owner, Canvas& canvas);

	UINT m_Width = 0;
	UINT m_Height = 0;
	std::vector<BitmapSegment> m_Segments;
};

}  // namespace Gfx
