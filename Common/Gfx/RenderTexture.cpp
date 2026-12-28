// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "RenderTexture.h"

namespace Gfx {

RenderTexture::RenderTexture(Canvas& canvas, UINT width, UINT height) : m_Bitmap()
{
	m_Bitmap.m_Width = width;
	m_Bitmap.m_Height = height;
	CreateBitmap(canvas, m_Bitmap, width, height);
}

void RenderTexture::InvalidateDeviceResources()
{
	m_Bitmap.InvalidateDeviceResources();
}

} // namespace Gfx
