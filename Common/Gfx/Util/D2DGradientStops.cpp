// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "D2DGradientStops.h"
#include "../GradientStopCollection.h"

namespace Gfx {

Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> Util::GradientStopBackend::Create(ID2D1DeviceContext* target, const GradientStopCollection& stops, bool altGamma)
{
	return Create(target, stops.m_Stops, altGamma);
}

Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> Util::GradientStopBackend::Create(ID2D1DeviceContext* target, std::span<const Stop> stops, bool altGamma)
{
	if (stops.empty()) return nullptr;

	Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> collection;
	const HRESULT hr = target->CreateGradientStopCollection(
		stops.data(),
		(UINT32)stops.size(),
		altGamma ? D2D1_GAMMA_1_0 : D2D1_GAMMA_2_2,
		D2D1_EXTEND_MODE_CLAMP,
		collection.GetAddressOf());
	if (FAILED(hr)) return nullptr;

	return collection;
}

}  // namespace Gfx
