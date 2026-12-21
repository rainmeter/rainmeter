// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"
#include <ctime>
#include <cfloat>
#ifndef _WIN32
#include <xlocale.h>
#endif

class MeasureTime : public Measure
{
public:
	MeasureTime(Skin* skin, const WCHAR* name);
	virtual ~MeasureTime();

	MeasureTime(const MeasureTime& other) = delete;
	MeasureTime& operator=(MeasureTime other) = delete;

	UINT GetTypeID() override { return TypeID<MeasureTime>(); }

	std::optional<UStringView> GetStringValue() override;

	void UpdateDelta();

	LARGE_INTEGER GetTimeStamp() { return m_Time; }

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;

private:
	static constexpr double c_LocalTimeZone = DBL_MIN;

	enum TIMESTAMP_TYPE
	{
		FIXED,
		DST_END,
		DST_START,
		DST_NEXT_END,
		DST_NEXT_START,
		INVALID
	};

#ifdef _WIN32
	size_t TimeToString(WCHAR* buffer, size_t size, const WCHAR* format, const tm* time);
#else
	size_t TimeToString(WCHAR* buffer, size_t size);
#endif
	void FillCurrentTime();
	void FreeLocale();

	UString m_Format;
#ifdef _WIN32
	_locale_t m_FormatLocale;
#else
	locale_t m_FormatLocale;
#endif

	LARGE_INTEGER m_Delta;
	LARGE_INTEGER m_Time;

	double m_TimeStamp;
	TIMESTAMP_TYPE m_TimeStampType;

	double m_TimeZone;
	bool m_DaylightSavingTime;
};
