// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Types.h"
#include <CoreGraphics/CoreGraphics.h>
#include <cstdint>

namespace Gfx {

class Bitmap;

struct PlatformBitmap
{
	uint32_t GetWidth() const { return m_Image ? (uint32_t)CGImageGetWidth(m_Image) : 0; }
	uint32_t GetHeight() const { return m_Image ? (uint32_t)CGImageGetHeight(m_Image) : 0; }
	bool HasDeviceResources() const { return m_Image != nullptr; }

	static bool SetImage(Bitmap& bitmap, CGImageRef image);

	CGImageRef m_Image = nullptr;
};

}  // namespace Gfx
