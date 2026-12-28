// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Bitmap.h"
#include "Util/EffectStream.h"

namespace Gfx {

Bitmap::Bitmap(const UString& path, int exifOrientation, bool createAlphaMask) :
	m_ExifOrientation(exifOrientation),
	m_Path(path),
	m_FileSize(0),
	m_FileTime(0),
	m_AlphaMask(),
	m_CreateAlphaMask(createAlphaMask)
{
}

Bitmap::Bitmap() :
	m_ExifOrientation(0),
	m_Path(USTR("")),
	m_FileSize(0),
	m_FileTime(0),
	m_AlphaMask(),
	m_CreateAlphaMask(false)
{
}

Bitmap::~Bitmap()
{
}

Util::EffectStream* Bitmap::CreateEffectStream()
{
	return new Util::EffectStream(this);
}

bool Bitmap::IsPixelOpaque(int px, int py) const
{
	if (px < 0 || py < 0 || px >= (int)m_Width || py >= (int)m_Height)
	{
		return true;
	}

	const size_t pixelCount = (size_t)m_Width * m_Height;
	if (m_AlphaMask.size() != pixelCount)
	{
		return true;
	}

	const size_t index = (size_t)py * m_Width + px;
	return m_AlphaMask[index] != 0;
}

}  // namespace Gfx
