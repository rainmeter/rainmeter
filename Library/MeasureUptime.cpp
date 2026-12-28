// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasureUptime.h"
#include "Rainmeter.h"
#include "System.h"
#include "../Common/TimeUtil.h"

MeasureUptime::MeasureUptime(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_AddDaysToHours(false),
	m_Seconds(0.0),
	m_SecondsDefined(false)
{
}

MeasureUptime::~MeasureUptime()
{
}

void MeasureUptime::ReadOptions(ConfigParser::OptionReader& reader)
{
	Measure::ReadOptions(reader);

	reader.ReadString<"Format">(m_Format, USTR("%4!i!d %3!i!:%2!02i!"));

	if (m_Format.find(USTR("%4")) == UString::npos)
	{
		m_AddDaysToHours = reader.ReadBool<"AddDaysToHours">(true);
	}
	else
	{
		m_AddDaysToHours = false;
	}

	// Don't allow negative seconds
	m_SecondsDefined = false;
	UString seconds = reader.ReadString<"SecondsValue">(USTR(""));
	if (!seconds.empty())
	{
		m_SecondsDefined = true;
		m_Seconds = (double)abs((__int64)reader.ReadFloat<"SecondsValue">(0.0));
	}
}

void MeasureUptime::UpdateValue()
{
	if (!m_SecondsDefined)
	{
		ULONGLONG ticks = TimeUtil::GetTick();
		m_Value = (double)(__int64)(ticks / 1000);
	}
	else
	{
		m_Value = m_Seconds;
	}
}

std::optional<UStringView> MeasureUptime::GetStringValue()
{
	static WCHAR buffer[MAX_LINE_LENGTH];

	size_t value = (size_t)m_Value;
	size_t time[4];

	time[0] = value % 60;
	time[1] = (value / 60) % 60;
	time[2] = (value / (60 * 60));
	time[3] = (value / (60 * 60 * 24));

	if (!m_AddDaysToHours)
	{
		time[2] %= 24;
	}

	DWORD length;
	__try
	{
		length = FormatMessage(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ARGUMENT_ARRAY, m_Format.c_str(), 0, 0, buffer, MAX_LINE_LENGTH, (char**)time);
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		LogErrorF(this, USTR("Uptime: \"Format=%s\" invalid"), m_Format.c_str());
		length = 0;
	}

	return CheckSubstitute(UStringView(buffer, length));
}
