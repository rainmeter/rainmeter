// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"

class MeasureTime : public Measure
{
public:
	MeasureTime(Skin* skin, const WCHAR* name);
	virtual ~MeasureTime();

	MeasureTime(const MeasureTime& other) = delete;
	MeasureTime& operator=(MeasureTime other) = delete;

	virtual UINT GetTypeID() { return TypeID<MeasureTime>(); }

	virtual std::optional<UStringView> GetStringValue();

	void UpdateDelta();

	LARGE_INTEGER GetTimeStamp() { return m_Time; }

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	virtual void UpdateValue();

private:
	enum TIMESTAMP_TYPE
	{
		FIXED,
		DST_END,
		DST_START,
		DST_NEXT_END,
		DST_NEXT_START,
		INVALID
	};

	size_t TimeToString(WCHAR* buf, size_t bufLen, const WCHAR* format, const tm* time);
	void FillCurrentTime();
	void FreeLocale();

	UString m_Format;
	_locale_t m_FormatLocale;

	LARGE_INTEGER m_Delta;
	LARGE_INTEGER m_Time;

	double m_TimeStamp;
	TIMESTAMP_TYPE m_TimeStampType;

	double m_TimeZone;
	bool m_DaylightSavingTime;
};
