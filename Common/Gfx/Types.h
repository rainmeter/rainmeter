// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#ifdef _WIN32
#include <d2d1_1.h>
#else
#include <cmath>
#include <numbers>
#endif

namespace Gfx {

struct Color
{
	enum NamedColor : uint32_t
	{
		Black = 0x000000,
		White = 0xffffff,
		Gray = 0x808080,
		Red = 0xff0000,
		Green = 0x008000,
		Yellow = 0xffff00,
		LightBlue = 0xadd8e6,
		SteelBlue = 0x4682b4
	};

	float r, g, b, a;

	constexpr Color() : Color(0, 0, 0, 0) {}
	constexpr Color(float red, float green, float blue, float alpha = 1.0f) : r(red), g(green), b(blue), a(alpha) {}
	constexpr explicit Color(uint32_t rgb, float alpha = 1.0f) :
		Color(((rgb >> 16) & 255) / 255.0f, ((rgb >> 8) & 255) / 255.0f, (rgb & 255) / 255.0f, alpha) {}

	bool operator==(const Color&) const = default;
};

#ifdef _WIN32
using Point = D2D1_POINT_2F;
using Size = D2D1_SIZE_F;
using Rect = D2D1_RECT_F;
using GradientStop = D2D1_GRADIENT_STOP;

class Transform
{
public:
	Transform(float m11, float m12, float m21, float m22, float dx, float dy) : m_Matrix(m11, m12, m21, m22, dx, dy) {}

	static Transform Identity() { return Transform(D2D1::Matrix3x2F::Identity()); }
	static Transform Translation(float x, float y) { return Transform(D2D1::Matrix3x2F::Translation(x, y)); }
	static Transform Rotation(float degrees, Point center = {}) { return Transform(D2D1::Matrix3x2F::Rotation(degrees, center)); }

	bool IsIdentity() const { return m_Matrix.IsIdentity(); }
	Transform operator*(const Transform& rhs) const { return Transform(m_Matrix * rhs.m_Matrix); }

private:
	friend class Canvas;
	friend class Shape;

	explicit Transform(const D2D1::Matrix3x2F& matrix) : m_Matrix(matrix) {}

	D2D1::Matrix3x2F m_Matrix;
};
#else
struct Point { float x, y; };
struct Size { float width, height; };
struct Rect { float left, top, right, bottom; };
struct GradientStop { float position; Color color; };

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
	float m_11, m_12, m_21, m_22, m_Dx, m_Dy;
};
#endif

namespace Util {
class EffectStream;
}

class ColorMatrix
{
public:
	explicit ColorMatrix(float value)
	{
		for (int row = 0; row < 5; ++row)
		{
			for (int col = 0; col < 4; ++col) m_Matrix.m[row][col] = value;
		}
	}

	explicit ColorMatrix(const std::array<float, 20>& values)
	{
		for (int row = 0; row < 5; ++row)
		{
			for (int col = 0; col < 4; ++col) m_Matrix.m[row][col] = values[row * 4 + col];
		}
	}

	float* operator[](std::size_t row) { return m_Matrix.m[row]; }
	const float* operator[](std::size_t row) const { return m_Matrix.m[row]; }

	bool operator==(const ColorMatrix& other) const
	{
		for (int i = 0; i < 5; ++i)
		{
			for (int j = 0; j < 4; ++j)
			{
				if (m_Matrix.m[i][j] != other[i][j]) return false;
			}
		}

		return true;
	}

private:
	friend class Util::EffectStream;

#ifdef _WIN32
	D2D1_MATRIX_5X4_F m_Matrix{};
#else
	struct { float m[5][4]; } m_Matrix{};
#endif
};

enum class SweepDirection { CounterClockwise, Clockwise };
enum class ArcSize { Small, Large };
enum class FigureEnd { Open, Closed };
enum class FillMode { Alternate, Winding };
enum class CombineMode { Union, Intersect, Xor, Exclude };
enum class CapStyle { Flat, Square, Round, Triangle };
enum class LineJoin { Miter, Bevel, Round, MiterOrBevel };
enum class StrokeTransform { Normal, Fixed };

struct PathSegment
{
	bool unstroked;
	bool roundJoin;
};

struct StrokeProperties
{
	CapStyle startCap = CapStyle::Flat;
	CapStyle endCap = CapStyle::Flat;
	CapStyle dashCap = CapStyle::Flat;
	LineJoin lineJoin = LineJoin::Miter;
	float miterLimit = 10.0f;
	float dashOffset = 0.0f;
};

}  // namespace Gfx
