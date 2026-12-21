// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "RenderTexture.h"

namespace Gfx {

struct RenderTexture::State
{
	CGContextRef m_Context = nullptr;
	Canvas* m_ActiveCanvas = nullptr;

	void UpdateBitmap(Bitmap& bitmap);
};

}  // namespace Gfx
