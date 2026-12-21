// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "RenderTexture_Mac.h"

namespace Gfx {

RenderTexture::~RenderTexture()
{
	InvalidateDeviceResources();
}

void RenderTexture::Resize(Canvas& canvas, UINT width, UINT height)
{
	if (m_State->m_Context && width == m_Bitmap.GetWidth() && height == m_Bitmap.GetHeight()) return;

	if (m_State->m_ActiveCanvas) m_State->m_ActiveCanvas->ResetTarget();

	if (!width || !height)
	{
		InvalidateDeviceResources();
		return;
	}

	CGContextRef context = Canvas::CreateBitmapContext(width, height);
	if (!context) return;

	InvalidateDeviceResources();
	m_State->m_Context = context;
	m_State->UpdateBitmap(m_Bitmap);
}

void RenderTexture::InvalidateDeviceResources()
{
	// Detach the canvas before releasing the context it may still be drawing into.
	if (m_State->m_ActiveCanvas) m_State->m_ActiveCanvas->ResetTarget();

	if (m_State->m_Context) CGContextRelease(m_State->m_Context);
	m_State->m_Context = nullptr;
	m_Bitmap.InvalidateDeviceResources();
}

void RenderTexture::State::UpdateBitmap(Bitmap& bitmap)
{
	if (!m_Context) return;

	CGImageRef image = CGBitmapContextCreateImage(m_Context);
	if (image)
	{
		PlatformBitmap::SetImage(bitmap, image);
		CGImageRelease(image);
	}
}

}  // namespace Gfx
