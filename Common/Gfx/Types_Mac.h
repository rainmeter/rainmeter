// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../WinTypes.h"
#include <cmath>
#include <numbers>

namespace Gfx {

struct Point { float x, y; };
struct Size { float width, height; };
struct Rect { float left, top, right, bottom; };

class Transform
{
public:
	constexpr Transform(float m11, float m12, float m21, float m22, float dx, float dy) :
		m_11(m11), m_12(m12), m_21(m21), m_22(m22), m_Dx(dx), m_Dy(dy) {}

	static constexpr Transform Identity() { return { 1, 0, 0, 1, 0, 0 }; }
	static constexpr Transform Translation(float x, float y) { return { 1, 0, 0, 1, x, y }; }

	static Transform Rotation(float degrees, Point center = {})
	{
		// Canvas can use an axis-aligned clip when quarter turns are exact.
		const double angle = std::remainder(degrees, 360.0);
		const double radians = angle * (std::numbers::pi / 180.0);
		const float c = std::abs(angle) == 90 ? 0.0f : (float)std::cos(radians);
		const float s = std::abs(angle) == 180 ? 0.0f : (float)std::sin(radians);
		return { c, s, -s, c, center.x * (1 - c) + center.y * s, center.y * (1 - c) - center.x * s };
	}

	bool IsIdentity() const { return m_11 == 1 && m_12 == 0 && m_21 == 0 && m_22 == 1 && m_Dx == 0 && m_Dy == 0; }

	Transform operator*(const Transform& rhs) const
	{
		return {
			m_11 * rhs.m_11 + m_12 * rhs.m_21, m_11 * rhs.m_12 + m_12 * rhs.m_22,
			m_21 * rhs.m_11 + m_22 * rhs.m_21, m_21 * rhs.m_12 + m_22 * rhs.m_22,
			m_Dx * rhs.m_11 + m_Dy * rhs.m_21 + rhs.m_Dx, m_Dx * rhs.m_12 + m_Dy * rhs.m_22 + rhs.m_Dy
		};
	}

private:
	friend class Canvas;
	friend class PlatformCanvas;
	friend class Shape;

	float m_11, m_12, m_21, m_22, m_Dx, m_Dy;
};

struct ColorMatrixStorage
{
	float m[5][4];
};

}  // namespace Gfx
