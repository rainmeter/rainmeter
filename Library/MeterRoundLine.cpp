// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeterRoundLine.h"
#include "Measure.h"
#include "Skin.h"
#include <algorithm>
#include <cmath>
#include "../Common/Gfx/Canvas.h"
#include "../Common/Gfx/Shape.h"

namespace {

constexpr FLOAT PI = 3.14159265358979323846f;
constexpr FLOAT PI2 = 2.0f * PI;

constexpr FLOAT ToDegrees(FLOAT x) { return x * (180.0f / PI); }
constexpr FLOAT Clamp(FLOAT num, FLOAT lower, FLOAT upper) { return std::max(lower, std::min(num, upper)); }

}

MeterRoundLine::MeterRoundLine(Skin* skin, const WCHAR* name) : Meter(skin, name),
	m_Solid(false),
	m_LineWidth(1.0),
	m_LineLength(20.0),
	m_LineStart(-1.0),
	m_StartAngle(0.0),
	m_RotationAngle(6.2832),
	m_CntrlAngle(true),
	m_CntrlLineStart(false),
	m_CntrlLineLength(false),
	m_LineStartShift(0.0),
	m_LineLengthShift(0.0),
	m_ValueRemainder(0),
	m_LineColor(Gfx::Color(Gfx::Color::Black)),
	m_Value(0.0)
{
}

MeterRoundLine::~MeterRoundLine()
{
}

void MeterRoundLine::ReadOptions(ConfigParser::OptionReader& reader)
{
	Meter::ReadOptions(reader);

	m_LineWidth = reader.ReadFloat<"LineWidth">(1.0);
	m_LineLength = reader.ReadFloat<"LineLength">(20.0);
	m_LineStart = reader.ReadFloat<"LineStart">(-1.0);
	m_StartAngle = reader.ReadFloat<"StartAngle">(0.0);
	m_RotationAngle = reader.ReadFloat<"RotationAngle">(6.2832);
	m_ValueRemainder = reader.ReadUInt<"ValueReminder">(0);		// Typo
	m_ValueRemainder = reader.ReadUInt<"ValueRemainder">(m_ValueRemainder);
	m_LineColor = reader.ReadColor<"LineColor">(Gfx::Color(Gfx::Color::Black));
	m_Solid = reader.ReadBool<"Solid">(false);
	m_CntrlAngle = reader.ReadBool<"ControlAngle">(true);
	m_CntrlLineStart = reader.ReadBool<"ControlStart">(false);
	m_CntrlLineLength = reader.ReadBool<"ControlLength">(false);
	m_LineStartShift = reader.ReadFloat<"StartShift">(0.0);
	m_LineLengthShift = reader.ReadFloat<"LengthShift">(0.0);
}

bool MeterRoundLine::Update()
{
	if (Meter::Update())
	{
		if (m_Measures.empty())
		{
			m_Value = 1.0;
			return true;
		}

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


bool MeterRoundLine::Draw(Gfx::Canvas& canvas)
{
	if (!Meter::Draw(canvas)) return false;

	const FLOAT rotationAngle = (FLOAT)m_RotationAngle;
	const FLOAT startAngle = (FLOAT)m_StartAngle;
	const FLOAT value = (FLOAT)m_Value;

	const FLOAT x = (FLOAT)GetX();
	const FLOAT y = (FLOAT)GetY();

	// Calculate the center of for the line
	const FLOAT cx = x + (FLOAT)m_W / 2.0f;
	const FLOAT cy = y + (FLOAT)m_H / 2.0f;

	const FLOAT lineStart = (FLOAT)(((m_CntrlLineStart) ? m_LineStartShift * m_Value : 0.0) + m_LineStart);
	const FLOAT lineLength = (FLOAT)(((m_CntrlLineLength) ? m_LineLengthShift * m_Value : 0.0) + m_LineLength);

	if (m_Solid)
	{
		const FLOAT angle = Clamp(rotationAngle * (m_CntrlAngle ? value : 1.0f), -PI2, PI2) + startAngle;

		const FLOAT e_cos = std::cos(angle);
		const FLOAT e_sin = std::sin(angle);

		const FLOAT sx = e_cos * lineStart + cx;
		const FLOAT sy = e_sin * lineStart + cy;
		const FLOAT ex = e_cos * lineLength + cx;
		const FLOAT ey = e_sin * lineLength + cy;

		const FLOAT sweepAngle = ToDegrees(Clamp(rotationAngle * value, -PI2, PI2));

		// Use a counter clockwise inner direction for sweep angles larger than 0 or
		// smaller than -360 (-6.283 radians). Apply a small offset to account for rounding errors.
		const Gfx::SweepDirection sweepInnerDir = ((sweepAngle > 0.0f) || (sweepAngle < -359.935f)) ?
			Gfx::SweepDirection::CounterClockwise : Gfx::SweepDirection::Clockwise;

		const Gfx::SweepDirection sweepOuterDir = sweepInnerDir == Gfx::SweepDirection::Clockwise ?
			Gfx::SweepDirection::CounterClockwise : Gfx::SweepDirection::Clockwise;

		const Gfx::ArcSize arcSize = std::abs(sweepAngle) < 180.0f ?
			Gfx::ArcSize::Small : Gfx::ArcSize::Large;

		const FLOAT s_cos = std::cos(startAngle + 0.001f);  // Offset angle in case drawing points are too close to each other
		const FLOAT s_sin = std::sin(startAngle + 0.001f);

		const FLOAT ix = lineStart * s_cos + cx;
		const FLOAT iy = lineStart * s_sin + cy;
		const FLOAT ox = lineLength * s_cos + cx;
		const FLOAT oy = lineLength * s_sin + cy;

		auto path = Gfx::Shape::Path(ix, iy, Gfx::FillMode::Alternate);
		if (!path) return false;
		path->SetFill(m_LineColor);
		path->SetStrokeWidth(0.0f);
		path->CreateStrokeStyle();

		path->AddPathLine(ox, oy);
		path->AddPathArc(ex, ey, lineLength, lineLength, sweepAngle, sweepOuterDir, arcSize);
		path->AddPathLine(sx, sy);
		path->AddPathArc(ix, iy, lineStart, lineStart, sweepAngle, sweepInnerDir, arcSize);

		path->ClosePath(Gfx::FigureEnd::Closed);
		canvas.DrawGeometry(*path, 0, 0);
	}
	else
	{
		const FLOAT angle = (FLOAT)(((m_CntrlAngle) ? m_RotationAngle * m_Value : m_RotationAngle) + m_StartAngle);

		const FLOAT e_cos = std::cos(angle);
		const FLOAT e_sin = std::sin(angle);

		const FLOAT sx = e_cos * lineStart + cx;
		const FLOAT sy = e_sin * lineStart + cy;
		const FLOAT ex = e_cos * lineLength + cx;
		const FLOAT ey = e_sin * lineLength + cy;

		auto line = Gfx::Shape::Line(sx, sy, ex, ey);
		if (!line) return false;
		line->SetStrokeFill(m_LineColor);
		line->SetStrokeWidth((FLOAT)m_LineWidth);
		line->CreateStrokeStyle();
		canvas.DrawGeometry(*line, 0, 0);
	}

	return true;
}

void MeterRoundLine::BindMeasures(ConfigParser::OptionReader& reader)
{
	BindPrimaryMeasure(reader, true);
}
