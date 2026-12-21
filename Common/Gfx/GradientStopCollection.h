// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Types.h"
#include <algorithm>
#include <cstddef>
#include <vector>

namespace Gfx {

namespace Util {
struct GradientStopBackend;
}

class GradientStopCollection
{
public:
	void Add(float position, const Color& color)
	{
		m_Stops.push_back({ position, { color.r, color.g, color.b, color.a } });
	}

	void AddTransparentStopIfSingle()
	{
		if (GetCount() == 1)
		{
			Add(m_Stops.front().position < 0.5f ? 1.0f : 0.0f, Color{});
		}
	}

	void Clear() { m_Stops.clear(); }
	bool IsEmpty() const { return m_Stops.empty(); }
	std::size_t GetCount() const { return m_Stops.size(); }

	bool operator==(const GradientStopCollection& other) const
	{
		return std::equal(m_Stops.begin(), m_Stops.end(), other.m_Stops.begin(), other.m_Stops.end(),
			[](const auto& lhs, const auto& rhs)
			{
				return lhs.position == rhs.position &&
					lhs.color.r == rhs.color.r && lhs.color.g == rhs.color.g &&
					lhs.color.b == rhs.color.b && lhs.color.a == rhs.color.a;
			});
	}

private:
	friend struct Util::GradientStopBackend;
	friend class Shape;
	friend class TextFormat;

#ifdef _WIN32
	using Stop = D2D1_GRADIENT_STOP;
#else
	struct Stop
	{
		float position;
		Color color;
	};
#endif  // _WIN32

	std::vector<Stop> m_Stops;
};

}  // namespace Gfx
