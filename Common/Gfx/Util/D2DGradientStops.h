// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <d2d1_1.h>
#include <span>
#include <wrl/client.h>

namespace Gfx {

class GradientStopCollection;

namespace Util {

struct GradientStopBackend
{
	using Stop = D2D1_GRADIENT_STOP;

	static Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> Create(ID2D1DeviceContext* target, const GradientStopCollection& stops, bool altGamma);
	static Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> Create(ID2D1DeviceContext* target, std::span<const Stop> stops, bool altGamma);
};

}  // namespace Util
}  // namespace Gfx
