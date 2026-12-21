// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Canvas.h"
#include <cmath>

namespace Gfx {

Canvas::Canvas() = default;

bool Canvas::EnumerateInstalledFontFamilies(UINT32& familyCount, UString& families)
{
	FontCollection collection;
	collection.InitializeCollection();
	return collection.GetSystemFontFamilies(familyCount, families);
}

void Canvas::ResetTransform()
{
	SetTransform(Gfx::Transform::Identity());
}

FLOAT Canvas::SnapToPixel(FLOAT value) const
{
	const FLOAT scale = GetDpiScale();
	return std::round(value * scale) / scale;
}

}  // namespace Gfx
