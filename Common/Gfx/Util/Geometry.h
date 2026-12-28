// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Types.h"

namespace Gfx {
namespace Util {

Gfx::Rect ToRectF(float x, float y, float w, float h);

Gfx::Point AddPoint2F(const Gfx::Point& point1, const Gfx::Point& point2);

Gfx::Point FindEdgePoint(const float theta, const float left, const float top, const float right, const float bottom);

bool RectContains(const Gfx::Rect& rect, const Gfx::Point& point);

}  // namespace Util
}  // namespace Gfx
