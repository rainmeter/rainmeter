// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"

#include "Geometry.h"

#include <cmath>
#include <numbers>

namespace Gfx {
namespace Util {

static constexpr float pi = std::numbers::pi_v<float>;

Gfx::Rect ToRectF(float x, float y, float w, float h)
{
	return Gfx::Rect(x, y, x + w, y + h);
}

Gfx::Point AddPoint2F(const Gfx::Point& point1, const Gfx::Point& point2)
{
	return Gfx::Point(point1.x + point2.x, point1.y + point2.y);
}

Gfx::Point FindEdgePoint(const float theta, const float left, const float top, const float right, const float bottom)
{
	float base_angle = theta;  // In degrees

	// Restrict |base_angle| to [0..360] degrees
	while (base_angle < 0.0f) base_angle += 360.0f;
	base_angle = fmodf(base_angle, 360.0f);

	// Convert |base_angle| from degrees to radians
	const float base_radians = base_angle * (pi / 180.0f);

	// Get the shape area diagonal
	const float width = right - left;
	const float height = bottom - top;
	const float rectangle_tangent = atan2f(height, width);

	// Find the quadrant the |base_angle| is in
	const int quadrant = (int)fmodf(base_angle / 90.0f, 4.0f) + 1;

	// Get the gradient axis angle based on quadrant the |base_radians| is in
	const float axis_angle = [&]() -> float
	{
		switch (quadrant)
		{
		default:
		case 1: return base_radians - pi * 0.0f;
		case 2: return pi * 1.0f - base_radians;
		case 3: return base_radians - pi * 1.0f;
		case 4: return pi * 2.0f - base_radians;
		}
	}();

	// Calculate the point by:
	// x = center of shape width  + half of shape area * cos(axis_angle - rectangle_tangent) * cos(base_angle)
	// y = center of shape height + half of shape area * cos(axis angle - rectangle_tangent) * sin(base_angle)
	const float half_area = sqrtf(powf(width, 2.0f) + powf(height, 2.0f)) / 2.0f;
	const float cos_axis = cosf(fabsf(axis_angle - rectangle_tangent));

	return Gfx::Point(
		left + (width / 2.0f) + (half_area * cos_axis * cosf(base_radians)),
		top + (height / 2.0f) + (half_area * cos_axis * sinf(base_radians)));
}

bool RectContains(const Gfx::Rect& rect, const Gfx::Point& point)
{
	return rect.left <= point.x && rect.right >= point.x && rect.top <= point.y && rect.bottom >= point.y;
}

}  // namespace Util
}  // namespace Gfx
