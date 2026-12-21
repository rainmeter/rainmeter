// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeterRotator.h"
#include "Measure.h"
#include "Skin.h"
#include <algorithm>
#include <cmath>
#include "../Common/Gfx/Canvas.h"

#define PI	(3.14159265358979323846)
#define CONVERT_TO_DEGREES(X)	((X) * (180.0 / PI))

MeterRotator::MeterRotator(Skin* skin, const WCHAR* name) : Meter(skin, name),
	m_Image(USTR("ImageName"), nullptr, false, skin),
	m_OffsetX(),
	m_OffsetY(),
	m_StartAngle(),
	m_RotationAngle(PI * 2.0),
	m_ValueRemainder(),
	m_Value()
{
}

MeterRotator::~MeterRotator()
{
}

void MeterRotator::Initialize()
{
	Meter::Initialize();

	// Load the bitmaps if defined
	if (!m_ImageName.empty())
	{
		m_Image.LoadImage(m_ImageName);
	}
	else if (m_Image.IsLoaded())
	{
		m_Image.DisposeImage();
	}
}

void MeterRotator::InvalidateDeviceResources()
{
	Meter::InvalidateDeviceResources();
	m_Image.InvalidateDeviceResources();
}

void MeterRotator::ReadOptions(ConfigParser::OptionReader& reader)
{
	auto& parser = m_Skin->GetParser();
	// Store the current values so we know if the image needs to be updated
	UString oldImageName = m_ImageName;

	Meter::ReadOptions(reader);

	reader.ReadString<"ImageName">(m_ImageName, USTR(""));
	if (!m_ImageName.empty())
	{
		// Read tinting options
		m_Image.ReadOptions(parser, reader);
	}

	m_OffsetX = reader.ReadFloat<"OffsetX">(0.0);
	m_OffsetY = reader.ReadFloat<"OffsetY">(0.0);
	m_StartAngle = reader.ReadFloat<"StartAngle">(0.0);
	m_RotationAngle = reader.ReadFloat<"RotationAngle">(PI * 2.0);

	m_ValueRemainder = reader.ReadInt<"ValueReminder">(0);		// Typo
	m_ValueRemainder = reader.ReadInt<"ValueRemainder">(m_ValueRemainder);

	if (m_Initialized)
	{
		Initialize();  // Reload the image
	}
}

bool MeterRotator::Update()
{
	if (Meter::Update() && !m_Measures.empty())
	{
		Measure* measure = m_Measures[0];
		if (m_ValueRemainder > 0)
		{
			LONGLONG time = (LONGLONG)measure->GetValue();
			m_Value = (double)(time % m_ValueRemainder);
			m_Value /= (double)m_ValueRemainder;
		}
		else
		{
			m_Value = measure->GetRelativeValue();
		}
		return true;
	}
	return false;
}


bool MeterRotator::Draw(Gfx::Canvas& canvas)
{
	if (!Meter::Draw(canvas)) return false;

	if (m_Image.IsLoaded())
	{
		Gfx::Bitmap* drawBitmap = m_Image.GetImage();
		const FLOAT width = (FLOAT)drawBitmap->GetWidth();
		const FLOAT height = (FLOAT)drawBitmap->GetHeight();

		Gfx::Rect meterRect = GetMeterRectPadding();

		FLOAT cx = meterRect.left + m_W / 2.0f;
		FLOAT cy = meterRect.top + m_H / 2.0f;

		// Calculate the rotation
		FLOAT angle = (FLOAT)(CONVERT_TO_DEGREES(m_RotationAngle * m_Value + m_StartAngle));

		// Get current transform
		Gfx::Transform matrix = Gfx::Transform::Identity();
		canvas.GetTransform(&matrix);

		canvas.SetTransform(
			Gfx::Transform::Translation((FLOAT)(-m_OffsetX), (FLOAT)(-m_OffsetY)) *
			Gfx::Transform::Rotation(angle) *
			Gfx::Transform::Translation(cx, cy) *
			matrix);

		const Gfx::Rect rect = Gfx::Rect(0.0f, 0.0f, width, height);
		canvas.DrawBitmap(drawBitmap, rect, rect);

		canvas.SetTransform(matrix);
	}

	return true;
}
