// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../WinTypes.h"
#include <array>
#include <cstddef>
#include <cstdint>

#ifdef _WIN32
#include "Types_Win.h"
#else
#include "Types_Mac.h"
#endif  // _WIN32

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

	ColorMatrixStorage m_Matrix{};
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
