// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Canvas.h"
#include "Bitmap.h"
#include "Util/BitmapLoader.h"

namespace Gfx {

BitmapSegment::BitmapSegment(Microsoft::WRL::ComPtr<ID2D1Bitmap1>& bitmap,
	UINT x, UINT y, UINT width, UINT height) :
	m_Bitmap(std::move(bitmap)),
	m_X(x),
	m_Y(y),
	m_Width(width),
	m_Height(height)
{
}

BitmapSegment::BitmapSegment(Microsoft::WRL::ComPtr<ID2D1Bitmap1>& bitmap, D2D1_RECT_U& rect) :
	m_Bitmap(std::move(bitmap)),
	m_X(rect.left),
	m_Y(rect.top),
	m_Width(rect.right),
	m_Height(rect.bottom)
{
}

BitmapSegment::BitmapSegment(Microsoft::WRL::ComPtr<ID2D1Bitmap1>& bitmap, WICRect& rect) :
	m_Bitmap(std::move(bitmap)),
	m_X(rect.X),
	m_Y(rect.Y),
	m_Width(rect.Width),
	m_Height(rect.Height)
{
}

void Bitmap::InvalidateDeviceResources()
{
	m_Segments.clear();
}

void PlatformBitmap::AddSegment(Bitmap& owner, Microsoft::WRL::ComPtr<ID2D1Bitmap1>& bitmap, UINT x, UINT y, UINT width, UINT height)
{
	owner.m_Segments.emplace_back(bitmap, x, y, width, height);
}

void PlatformBitmap::AddSegment(Bitmap& owner, Microsoft::WRL::ComPtr<ID2D1Bitmap1>& bitmap, D2D1_RECT_U& rect)
{
	owner.m_Segments.emplace_back(bitmap, rect);
}

void PlatformBitmap::AddSegment(Bitmap& owner, Microsoft::WRL::ComPtr<ID2D1Bitmap1>& bitmap, WICRect& rect)
{
	owner.m_Segments.emplace_back(bitmap, rect);
}

bool Bitmap::Load(const Canvas& canvas)
{
	return SUCCEEDED(Util::BitmapLoader::LoadBitmapFromFile(canvas, this));
}

void PlatformBitmap::SetSize(Bitmap& owner, UINT width, UINT height)
{
	owner.m_Width = width;
	owner.m_Height = height;
}

bool Bitmap::GetPixel(Canvas& canvas, int px, int py, Gfx::Color& color)
{
	// TODO: Create a duplicate bitmap for every one with CPU_READ instead of creating a small 1 px bitmap?
	// Maybe have a 1px bitmap in Canvas since we won't ever check two different bitmaps at once and use that to fetch the pixel data?
	// Creating a bitmap every time we have to check a pixel is bad though, so we should consider the above.
	Microsoft::WRL::ComPtr<ID2D1Bitmap1> bitmap;
	D2D1_BITMAP_PROPERTIES1 bProps = D2D1::BitmapProperties1(
		D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
		D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
	HRESULT hr = canvas.m_Target->CreateBitmap(
		D2D1::SizeU(1, 1),
		nullptr,
		0,
		bProps,
		bitmap.ReleaseAndGetAddressOf());
	if (FAILED(hr)) return false;

	// Verify that the pixel was actually set
	bool found = false;
	for (auto& it : m_Segments)
	{
		const auto rect = it.GetRect();
		if (rect.left < px && rect.top < py && px <= rect.left + rect.right && py <= rect.top + rect.bottom)
		{
			const auto point = D2D1::Point2U(0, 0);
			const auto srcRect = D2D1::RectU(
				(UINT32)(px - rect.left),
				(UINT32)(py - rect.top),
				(UINT32)(px - rect.left + 1),
				(UINT32)(py - rect.top + 1));
			bitmap->CopyFromBitmap(&point, it.GetBitmap(), &srcRect);
			found = true;
			break;
		}
	}

	if (!found) return false;

	D2D1_MAPPED_RECT data = { 0 };
	hr = bitmap->Map(D2D1_MAP_OPTIONS_READ, &data);
	if (FAILED(hr)) return false;

	color.r = data.bits[0];
	color.g = data.bits[1];
	color.b = data.bits[2];
	color.a = data.bits[3];

	hr = bitmap->Unmap();
	return SUCCEEDED(hr);
}

bool PlatformBitmap::BuildAlphaMask(Bitmap& owner, Canvas& canvas)
{
	const UINT64 pixelCount64 = (UINT64)owner.m_Width * owner.m_Height;
	const size_t pixelCount = (size_t)pixelCount64;
	if ((UINT64)pixelCount != pixelCount64)
	{
		return false;
	}

	std::vector<BYTE> alphaMask(pixelCount);
	for (auto& segment : owner.m_Segments)
	{
		const UINT segmentW = segment.GetWidth();
		const UINT segmentH = segment.GetHeight();
		if (segmentW == 0 || segmentH == 0)
		{
			continue;
		}
		if (segment.GetX() > owner.m_Width || segment.GetY() > owner.m_Height ||
			segmentW > owner.m_Width - segment.GetX() || segmentH > owner.m_Height - segment.GetY())
		{
			return false;
		}

		Microsoft::WRL::ComPtr<ID2D1Bitmap1> bitmap;
		D2D1_BITMAP_PROPERTIES1 bProps = D2D1::BitmapProperties1(
			D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
			D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
		HRESULT hr = canvas.m_Target->CreateBitmap(
			D2D1::SizeU(segmentW, segmentH),
			nullptr,
			0,
			bProps,
			bitmap.ReleaseAndGetAddressOf());
		if (FAILED(hr)) return false;

		const auto point = D2D1::Point2U(0, 0);
		hr = bitmap->CopyFromBitmap(&point, segment.GetBitmap(), nullptr);
		if (FAILED(hr)) return false;

		D2D1_MAPPED_RECT data = { 0 };
		hr = bitmap->Map(D2D1_MAP_OPTIONS_READ, &data);
		if (FAILED(hr)) return false;

		for (UINT y = 0; y < segmentH; ++y)
		{
			const size_t dstRow = (size_t)(segment.GetY() + y) * owner.m_Width + segment.GetX();
			const size_t srcRow = (size_t)y * data.pitch;
			for (UINT x = 0; x < segmentW; ++x)
			{
				alphaMask[dstRow + x] = data.bits[srcRow + (size_t)x * 4 + 3];
			}
		}

		hr = bitmap->Unmap();
		if (FAILED(hr)) return false;
	}

	owner.m_AlphaMask.swap(alphaMask);
	return true;
}

bool Bitmap::GetFileInfo(const UString& path, FileInfo* fileInfo)
{
	return SUCCEEDED(Util::BitmapLoader::GetFileInfo(path, fileInfo));
}
}  // namespace Gfx
