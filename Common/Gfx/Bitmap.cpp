// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Bitmap.h"
#include "Util/EffectStream.h"

namespace Gfx {

bool FileInfo::isValid() const
{
#ifdef _WIN32
	return !m_Path.empty() && m_FileSize != 0 && m_FileTime != 0;
#else
	return !m_Path.empty() && m_FileSize != 0;
#endif  // _WIN32
}

Bitmap::Bitmap(const UString& path, int exifOrientation, bool createAlphaMask) :
	m_FileInfo{ path },
	m_ExifOrientation(exifOrientation),
	m_CreateAlphaMask(createAlphaMask)
{
}

Bitmap::~Bitmap()
{
	InvalidateDeviceResources();
}

bool Bitmap::HasFileChanged(const UString& file)
{
	if (file.empty() || file != m_FileInfo.m_Path) return true;

	FileInfo info;
	return !GetFileInfo(file, &info) ||
		info.m_FileSize != m_FileInfo.m_FileSize ||
		info.m_FileTime != m_FileInfo.m_FileTime;
}

Util::EffectStream* Bitmap::CreateEffectStream()
{
	return new Util::EffectStream(this);
}

bool Bitmap::IsPixelOpaque(int px, int py) const
{
	const uint32_t width = GetWidth();
	const UINT height = GetHeight();
	if (px < 0 || py < 0 || (uint32_t)px >= width || (uint32_t)py >= height) return true;

	const size_t pixelCount = (size_t)width * height;
	if (m_AlphaMask.size() != pixelCount) return true;

	return m_AlphaMask[(size_t)py * width + px] != 0;
}

}  // namespace Gfx
