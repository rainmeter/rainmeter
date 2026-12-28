// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Canvas.h"
#include <cmath>

namespace Gfx {

Canvas::Canvas() = default;
Canvas::~Canvas() = default;

bool Canvas::EnumerateInstalledFontFamilies(UINT32& familyCount, UString& families)
{
	bool success = false;
	FontCollection* collection = new FontCollection();
	collection->InitializeCollection();

	success = collection->GetSystemFontFamilies(familyCount, families);

	if (collection)
	{
		delete collection;
		collection = nullptr;
	}

	return success;
}

void Canvas::ResetTransform()
{
	SetTransform(Gfx::Transform::Identity());
}

FLOAT Canvas::SnapToPixel(FLOAT value) const
{
	const FLOAT scale = m_Dpi / 96.0f;
	return roundf(value * scale) / scale;
}

}  // namespace Gfx
