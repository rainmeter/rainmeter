// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Types.h"
#include <algorithm>
#include <cstddef>
#include <vector>

#ifdef _WIN32
#include "Util/D2DGradientStops.h"
#endif

namespace Gfx {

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
#ifdef _WIN32
	friend struct Util::GradientStopBackend;
	using Stop = Util::GradientStopBackend::Stop;
#else
	struct Stop
	{
		float position;
		Color color;
	};
#endif

	std::vector<Stop> m_Stops;
};

}  // namespace Gfx
