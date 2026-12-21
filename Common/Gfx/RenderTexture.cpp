// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "RenderTexture.h"
#ifndef _WIN32
#include "RenderTexture_Mac.h"
#endif  // _WIN32

namespace Gfx {

RenderTexture::RenderTexture(Canvas& canvas, UINT width, UINT height) :
#ifndef _WIN32
	m_State(std::make_unique<State>()),
#endif  // _WIN32
	m_Bitmap(UString())
{
	Resize(canvas, width, height);
}

}  // namespace Gfx
