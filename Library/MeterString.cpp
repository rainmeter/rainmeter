// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeterString.h"
#include "../Common/WideString.h"
#include "../Common/Gfx/Canvas.h"
#include "Skin.h"
#include "Measure.h"

#define PI	(3.14159265f)
#define CONVERT_TO_DEGREES(X)	((X) * (180.0f / PI))

MeterString::MeterString(Skin* skin, const WCHAR* name) : MeterStringBase(skin, name),
	m_Angle(),
	m_AutoScale(AUTOSCALE_OFF),
	m_Scale(1.0),
	m_NoDecimals(true),
	m_Percentual(true),
	m_NumOfDecimals(-1),
	m_TrailingSpaces(false)
{
}

MeterString::~MeterString()
{
}

void MeterString::ReadOptions(ConfigParser::OptionReader& reader)
{
	auto& parser = m_Skin->GetParser();
	MeterStringBase::ReadOptions(reader);

	reader.ReadString<"Prefix">(m_Prefix, USTR(""));
	reader.ReadString<"Postfix">(m_Postfix, USTR(""));
	reader.ReadString<"Text">(m_Text, USTR(""));

	m_Angle = (FLOAT)reader.ReadFloat<"Angle">(0.0);

	m_Percentual = reader.ReadBool<"Percentual">(false);
	m_NumOfDecimals = reader.ReadInt<"NumOfDecimals">(-1);

	const UString& autoscale = reader.ReadString<"AutoScale">(USTR("0"));
	int autoscaleValue = (int)wcstol(autoscale.c_str(), nullptr, 10);
	if (autoscaleValue == 0)
	{
		m_AutoScale = AUTOSCALE_OFF;
	}
	else
	{
		if (autoscale.find_last_of(USTR("kK")) == UString::npos)
		{
			m_AutoScale = (autoscaleValue == 2) ? AUTOSCALE_1000 : AUTOSCALE_1024;
		}
		else
		{
			m_AutoScale = (autoscaleValue == 2) ? AUTOSCALE_1000K : AUTOSCALE_1024K;
		}
	}

	const UString& scale = reader.ReadString<"Scale">(USTR("1"));
	m_NoDecimals = (scale.find(USTR('.')) == UString::npos);
	m_Scale = parser.ParseDouble(scale.c_str(), 1);

	m_TrailingSpaces = reader.ReadBool<"TrailingSpaces">(false);
}

bool MeterString::Update()
{
	if (Meter::Update())
	{
		int decimals = (m_NumOfDecimals != -1) ? m_NumOfDecimals : (m_NoDecimals && (m_Percentual || m_AutoScale == AUTOSCALE_OFF)) ? 0 : 1;

		// Create the text
		m_PreviousString.swap(m_String);
		m_String.assign(m_Prefix);
		if (!m_Measures.empty())
		{
			if (m_Text.empty())
			{
				m_String += m_Measures[0]->GetStringOrFormattedValue(
					m_AutoScale, m_Scale, decimals, m_Percentual);
			}
			else
			{
				UString tmpText = m_Text;
				ReplaceMeasures(tmpText, m_AutoScale, m_Scale, decimals, m_Percentual);
				m_String += tmpText;
			}
		}
		else
		{
			m_String += m_Text;
		}
		if (!m_Postfix.empty()) m_String += m_Postfix;

		ApplyCase(m_String);

		for (size_t i = 0; i < m_String.length(); ++i)
		{
			if (m_String[i] == USTR('\u00A0') ||  // No-Break Space
				m_String[i] == USTR('\u205F'))    // Medium Mathematical Space
			{
				// Ugly hack to make D2D render trailing spaces followed by a non-breaking space
				// correctly. By default, D2D ignores all trailing whitespace. Both GDI+ and D2D,
				// however, acknowledge the presense of the zero-width space (and give it a width
				// of 0px), so we append the zero-width space after each non-breaking space.
				++i;
				m_String.insert(i, 1, USTR('\u200B'));
			}
			else if (m_String[i] == USTR('\r'))
			{
				// GDI+ seems to ignore carriage returns, so strip it entirely to make it behave
				// similarly with D2D as well.
				m_String.erase(i, 1);
				--i;
			}
		}

		if (m_TrailingSpaces)
		{
			m_String += USTR('\u200B');
		}

		// Measuring the text is the expensive part of the update, so it is left alone while the
		// text and everything it is measured against stay the same.
		if (m_NeedsTextMeasurement || m_String != m_PreviousString)
		{
			UpdateTextFormat();
			m_NeedsTextMeasurement = !UpdateAutoSize();
		}

		return true;
	}
	return false;
}

bool MeterString::Draw(Gfx::Canvas& canvas)
{
	if (!Meter::Draw(canvas)) return false;

	if (m_Angle == 0.0f) return DrawString(canvas);

	Gfx::Transform matrix = Gfx::Transform::Identity();
	canvas.GetTransform(&matrix);

	// GDI+ compatibility: the text rotates about its own anchor, which follows StringAlign.
	const Gfx::Rect rect = GetMeterRectPadding();
	FLOAT cx = rect.left;
	switch (m_TextFormat->GetHorizontalAlignment())
	{
	case Gfx::HorizontalAlignment::Center: cx = (rect.left + rect.right) / 2.0f; break;
	case Gfx::HorizontalAlignment::Right:  cx = rect.right; break;
	default: break;
	}

	canvas.SetTransform(
		Gfx::Transform::Rotation(CONVERT_TO_DEGREES(m_Angle), Gfx::Point(cx, rect.top)) * matrix);

	const bool result = DrawString(canvas);

	canvas.SetTransform(matrix);
	return result;
}

void MeterString::BindMeasures(ConfigParser::OptionReader& reader)
{
	if (BindPrimaryMeasure(reader, true))
	{
		BindSecondaryMeasures(reader);
	}
}
