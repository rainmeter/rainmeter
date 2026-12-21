// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Types.h"
#include <memory>
#include <d2d1_1.h>
#include <wrl/client.h>

namespace Gfx {

struct PlatformShapeBrush
{
	void MarkChanged() { changed = true; }

	Microsoft::WRL::ComPtr<ID2D1Brush> brush;
	bool changed = true;
};

struct PlatformShapeStroke
{
	Microsoft::WRL::ComPtr<ID2D1StrokeStyle1> style;
};

struct PlatformShape
{
	PlatformShape() = default;
	PlatformShape(const PlatformShape& other);
	PlatformShape(PlatformShape&&) = default;
	PlatformShape& operator=(PlatformShape&&) = default;

	struct PathData
	{
		Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
		Microsoft::WRL::ComPtr<ID2D1PathGeometry> path;
	};

	std::unique_ptr<PathData> m_PathData;
	Microsoft::WRL::ComPtr<ID2D1Geometry> m_Geometry;
};

}  // namespace Gfx
