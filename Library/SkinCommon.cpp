// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Skin.h"
#include "Measure.h"
#include "Meter.h"
#include "../Common/Gfx/RenderTexture.h"
#include <unordered_map>

void Skin::UpdateRelativeMeters()
{
	if (!m_ResetRelativeMeters) return;

	std::unordered_map<Meter*, Meter*> containers;
	Meter* previousMeter = nullptr;

	for (const auto& item : m_Meters)
	{
#ifdef _WIN32
		Meter* meter = item;
#else
		Meter* meter = item.get();
#endif  // _WIN32

		if (meter->IsContained())
		{
			// Contained meters can only be relative to other meters contained
			// in the same container, or to the container itself.
			Meter* container = meter->GetContainerMeter();
			auto previous = containers.find(container);
			if (previous != containers.end())
			{
				meter->SetRelativeMeter(previous->second);
			}
			else
			{
				meter->SetRelativeMeter(container);
			}

			containers[container] = meter;
			continue;
		}

		if (meter->IsContainer())
		{
			// Container meters can only be relative to other non-contained meters
			containers[meter] = meter;
		}

		meter->SetRelativeMeter(previousMeter);
		previousMeter = meter;
	}

	m_ResetRelativeMeters = false;
}

bool Skin::UpdateMeasure(Measure* measure, bool force)
{
	bool bUpdate = false;

	if (force)
	{
		measure->ResetUpdateCounter();
	}

	int updateDivider = measure->GetUpdateDivider();
	if (updateDivider >= 0 || force)
	{
		const bool rereadOptions = measure->HasDynamicVariables() && (measure->GetUpdateCounter() + 1) >= updateDivider;
		bUpdate = measure->Update(rereadOptions);
	}

	return bUpdate;
}

bool Skin::UpdateMeterValue(Meter* meter, bool force)
{
	if (force) meter->ResetUpdateCounter();

	const int updateDivider = meter->GetUpdateDivider();
	if (updateDivider < 0 && !force) return false;

	if (meter->HasDynamicVariables() && meter->GetUpdateCounter() + 1 >= updateDivider)
	{
		meter->ReadOptions(m_Parser, true);

#ifndef _WIN32
		UpdateRelativeMeters();
#endif  // _WIN32
	}

	return meter->Update();
}

bool Skin::DrawContainerTextures(Meter* container)
{
	container->ResizeContainerTextures();
	auto content = container->GetContainerContentTexture();
	auto mask = container->GetContainerTexture();
	if (!mask->GetBitmap()->HasDeviceResources() || !m_Canvas.SetTarget(content)) return false;

	m_Canvas.Clear();
	const auto offset = Gfx::Transform::Translation(-(FLOAT)container->GetX(), -(FLOAT)container->GetY());
	for (auto item : container->GetContainerItems())
	{
		m_Canvas.SetTransform(item->GetTransformationMatrix() * offset);
		item->Draw(m_Canvas);
	}

	m_Canvas.ResetTransform();
	if (!m_Canvas.SetTarget(mask))
	{
		m_Canvas.ResetTarget();
		return false;
	}

	m_Canvas.Clear();
	m_Canvas.SetTransform(container->GetTransformationMatrix() * offset);
	container->Draw(m_Canvas);
	m_Canvas.ResetTransform();
	return true;
}
