// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Types.h"
#include <memory>
#include <CoreGraphics/CoreGraphics.h>

namespace Gfx {

struct PlatformShapeBrush
{
	void MarkChanged() {}
};

struct PlatformShapeStroke
{
};

struct PlatformShape
{
	PlatformShape() = default;
	PlatformShape(const PlatformShape& other);
	PlatformShape(PlatformShape&&) = default;
	PlatformShape& operator=(PlatformShape&&) = default;

	using PathPtr = std::unique_ptr<const CGPath, void (*)(CGPathRef)>;
	PathPtr m_Geometry{ nullptr, CGPathRelease };
	PathPtr m_StrokePath{ nullptr, CGPathRelease };
	Gfx::FillMode m_FillMode = Gfx::FillMode::Alternate;
	Gfx::StrokeTransform m_StrokeTransform = Gfx::StrokeTransform::Fixed;
	Gfx::PathSegment m_Flags{};
	CGPoint m_PathStart{};
	bool m_BuildingPath = false;
	bool m_HasUnstrokedSegments = false;
};

}  // namespace Gfx
