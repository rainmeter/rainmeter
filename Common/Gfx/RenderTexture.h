// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Bitmap.h"
#include "Canvas.h"
#include <memory>

namespace Gfx {

class RenderTexture
{
public:
	RenderTexture(Canvas& canvas, UINT width, UINT height);

	~RenderTexture();
	RenderTexture(const RenderTexture&) = delete;
	RenderTexture& operator=(const RenderTexture&) = delete;

	void Resize(Canvas& canvas, UINT width, UINT height);
	void InvalidateDeviceResources();

	Bitmap* GetBitmap() { return &m_Bitmap; }

private:
	friend class Canvas;
#ifndef _WIN32
	struct State;
	std::unique_ptr<State> m_State;
#endif  // _WIN32

	Bitmap m_Bitmap;
};

} // namespace Gfx
