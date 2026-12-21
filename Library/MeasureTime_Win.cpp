// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasureTime.h"
#include "Rainmeter.h"
#include "Util.h"
#include <cfloat>
#include <ctime>

int GetYearDay(int year, int month, int day)
{
	static const int dates[] = {  0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
	int yearDay = dates[month - 1] + day;

	if (month > 2 && ((((year % 4) == 0) && ((year % 100) != 0)) || (year % 400) == 0))
	{
		++yearDay;
	}

	return yearDay - 1;
}

// GetTimeZoneChangeDate by: Henrik Haftmann
// Via: https://msdn.microsoft.com/en-us/library/windows/desktop/ms724421%28v=vs.85%29.aspx#1
bool GetTimeZoneChangeDate(SYSTEMTIME* st)
{
	FILETIME ft;
	int nWeek = st->wDay - 1;	//wDay is 1-5, convert to 0 based
	if (!st->wMonth || !st->wYear || nWeek >= 8) return false;

	int day = st->wDayOfWeek;
	if (nWeek >= 4)
	{
		nWeek = 3 - nWeek;

		// calculate last day and day-of-week of given month
		for (st->wDay = 31; !SystemTimeToFileTime(st, &ft); st->wDay--)
		{
			if (st->wDay == 28) return false;
		}

		FileTimeToSystemTime(&ft, st);
		int last = st->wDayOfWeek;
		st->wDayOfWeek = (WORD)day;
		day -= last;

		if (day <= 0) nWeek++;
	}
	else
	{
		st->wDay = 1;
		if (!SystemTimeToFileTime(st, &ft)) return false;

		FileTimeToSystemTime(&ft, st);
		int first = st->wDayOfWeek;
		st->wDayOfWeek = (WORD)day;
		day -= first;

		if (day < 0) nWeek++;
	}

	st->wDay += day + nWeek * 7;
	return true;
}

size_t MeasureTime::TimeToString(WCHAR* buf, size_t bufLen, const WCHAR* format, const struct tm* time)
{
	size_t length = 0;
	if (bufLen > 0)
	{
		_invalid_parameter_handler oldHandler = _set_thread_local_invalid_parameter_handler(RmNullCRTInvalidParameterHandler);
		_CrtSetReportMode(_CRT_ASSERT, 0);

		errno = 0;
		if (m_FormatLocale)
		{
			length = _wcsftime_l(buf, bufLen, format, time, m_FormatLocale);
		}
		else
		{
			length = wcsftime(buf, bufLen, format, time);
		}
		if (errno == EINVAL)
		{
			LogErrorF(this, L"Time: \"Format=%s\" invalid", format);
			buf[0] = 0;
			length = 0;
		}

		_set_thread_local_invalid_parameter_handler(oldHandler);
	}
	return length;
}

void MeasureTime::FillCurrentTime()
{
	auto getTZSysTime = [&](bool getDaylight) -> DWORD
	{
		SYSTEMTIME st = { 0 };
		if (m_TimeStamp == DBL_MIN)
		{
			GetSystemTime(&st);
			m_TimeStamp = (int)st.wYear;
		}

		TIME_ZONE_INFORMATION tzi = { 0 };
		DWORD ret = GetTimeZoneInformation(&tzi);
		st = getDaylight ? tzi.DaylightDate : tzi.StandardDate;
		st.wYear = (int)m_TimeStamp;

		if (ret == 0 || !GetTimeZoneChangeDate(&st))
		{
			m_Time.QuadPart = 0;
			return ret;
		}

		FILETIME ft = { 0 };
		SystemTimeToFileTime(&st, &ft);
		m_Time.HighPart = ft.dwHighDateTime;
		m_Time.LowPart = ft.dwLowDateTime;
		return ret;
	};

	auto getCurrentTime = [&]() -> void
	{
		FILETIME ftUTCTime;
		GetSystemTimeAsFileTime(&ftUTCTime);

		// Modify the ltime to match the current timezone
		// This way we can use the value also for the clock
		m_Time.HighPart = ftUTCTime.dwHighDateTime;
		m_Time.LowPart = ftUTCTime.dwLowDateTime;

		m_Time.QuadPart += m_Delta.QuadPart;
	};

	if (m_TimeStampType == DST_END)
	{
		getTZSysTime(false);
	}
	else if (m_TimeStampType == DST_START)
	{
		getTZSysTime(true);
	}
	else if (m_TimeStampType == DST_NEXT_END)
	{
		if (getTZSysTime(false) != 0)
		{
			LARGE_INTEGER dstStandard = m_Time;
			getCurrentTime();
			if (m_Time.QuadPart < dstStandard.QuadPart)
			{
				m_Time = dstStandard;
			}
			else
			{
				// Get next year's DST end date/time
				++m_TimeStamp;
				getTZSysTime(false);
			}
		}
	}
	else if (m_TimeStampType == DST_NEXT_START)
	{
		if (getTZSysTime(true) != 0)
		{
			LARGE_INTEGER dstDaylight = m_Time;
			getCurrentTime();
			if (m_Time.QuadPart < dstDaylight.QuadPart)
			{
				m_Time = dstDaylight;
			}
			else
			{
				// Get next year's DST start date/time
				++m_TimeStamp;
				getTZSysTime(true);
			}
		}
	}
	else if (m_TimeStamp < 0.0) // m_TimeStampType == INVALID
	{
		getCurrentTime();
	}
	else // m_TimeStampType == FIXED
	{
		m_Time.QuadPart = (LONGLONG)(m_TimeStamp * 10000000);
	}
}

void MeasureTime::UpdateValue()
{
	FillCurrentTime();

	if (!m_Format.empty())
	{
		// If there is some date format, parse the value from it instead
		WCHAR* tmpSz = new WCHAR[MAX_LINE_LENGTH];
		SYSTEMTIME sysToday = { 0 };
		FILETIME ftToday = { 0 };

		tmpSz[0] = 0;

		ftToday.dwHighDateTime = m_Time.HighPart;
		ftToday.dwLowDateTime = m_Time.LowPart;

		FileTimeToSystemTime(&ftToday, &sysToday);

		const WCHAR* format = m_Format.c_str();
		if (_wcsicmp(L"locale-time", format) == 0)
		{
			GetTimeFormat(LOCALE_USER_DEFAULT, 0, &sysToday, nullptr, tmpSz, MAX_LINE_LENGTH);
		}
		else if (_wcsicmp(L"locale-date", format) == 0)
		{
			GetDateFormat(LOCALE_USER_DEFAULT, 0, &sysToday, nullptr, tmpSz, MAX_LINE_LENGTH);
		}
		else
		{
			struct tm today = { 0 };
			today.tm_isdst = 0;
			today.tm_hour = sysToday.wHour;
			today.tm_mday = sysToday.wDay;
			today.tm_min = sysToday.wMinute;
			today.tm_mon = sysToday.wMonth - 1;
			today.tm_sec = sysToday.wSecond;
			today.tm_wday = sysToday.wDayOfWeek;
			today.tm_yday = GetYearDay(sysToday.wYear, sysToday.wMonth, sysToday.wDay);
			today.tm_year = sysToday.wYear - 1900;

			TimeToString(tmpSz, MAX_LINE_LENGTH, format, &today);
		}

		m_Value = wcstod(tmpSz, nullptr);

		delete [] tmpSz;
		tmpSz = nullptr;
	}
	else
	{
		m_Value = (double)(m_Time.QuadPart / 10000000);
	}
}


std::optional<UStringView> MeasureTime::GetStringValue()
{
	static WCHAR tmpSz[MAX_LINE_LENGTH];
	struct tm today = { 0 };
	size_t length;

	SYSTEMTIME sysToday = { 0 };
	FILETIME ftToday = { 0 };
	ftToday.dwHighDateTime = m_Time.HighPart;
	ftToday.dwLowDateTime = m_Time.LowPart;

	FileTimeToSystemTime(&ftToday, &sysToday);

	today.tm_isdst = 0;
	today.tm_hour = sysToday.wHour;
	today.tm_mday = sysToday.wDay;
	today.tm_min = sysToday.wMinute;
	today.tm_mon = sysToday.wMonth - 1;
	today.tm_sec = sysToday.wSecond;
	today.tm_wday = sysToday.wDayOfWeek;
	today.tm_yday = GetYearDay(sysToday.wYear, sysToday.wMonth, sysToday.wDay);
	today.tm_year = sysToday.wYear - 1900;

	// Create the string
	if (!m_Format.empty())
	{
		const WCHAR* format = m_Format.c_str();
		if (_wcsicmp(L"locale-time", format) == 0)
		{
			const int result = GetTimeFormat(LOCALE_USER_DEFAULT, 0, &sysToday, nullptr, tmpSz, MAX_LINE_LENGTH);
			length = result > 0 ? result - 1 : 0;
		}
		else if (_wcsicmp(L"locale-date", format) == 0)
		{
			const int result = GetDateFormat(LOCALE_USER_DEFAULT, 0, &sysToday, nullptr, tmpSz, MAX_LINE_LENGTH);
			length = result > 0 ? result - 1 : 0;
		}
		else
		{
			length = TimeToString(tmpSz, MAX_LINE_LENGTH, format, &today);
		}
	}
	else
	{
		length = TimeToString(tmpSz, MAX_LINE_LENGTH, L"%H:%M:%S", &today);
	}

	return CheckSubstitute(UStringView(tmpSz, length));
}

void MeasureTime::UpdateDelta()
{
	if (m_TimeZone == c_LocalTimeZone)
	{
		SYSTEMTIME sysLocalTime = { 0 }, sysUTCTime = { 0 };
		GetLocalTime(&sysLocalTime);
		GetSystemTime(&sysUTCTime);

		FILETIME ftLocalTime = { 0 }, ftUTCTime = { 0 };
		SystemTimeToFileTime(&sysLocalTime, &ftLocalTime);
		SystemTimeToFileTime(&sysUTCTime, &ftUTCTime);

		LARGE_INTEGER largeInt1 = { 0 }, largeInt2 = { 0 };
		largeInt1.HighPart = ftLocalTime.dwHighDateTime;
		largeInt1.LowPart = ftLocalTime.dwLowDateTime;
		largeInt2.HighPart = ftUTCTime.dwHighDateTime;
		largeInt2.LowPart = ftUTCTime.dwLowDateTime;

		m_Delta.QuadPart = largeInt1.QuadPart - largeInt2.QuadPart;
	}
	else
	{
		time_t now = 0;
		time(&now);
		tm* today = localtime(&now);
		if (m_DaylightSavingTime && today->tm_isdst)
		{
			// Add DST
			TIME_ZONE_INFORMATION tzi = { 0 };
			GetTimeZoneInformation(&tzi);

			m_Delta.QuadPart = (LONGLONG)((m_TimeZone * 3600) - tzi.DaylightBias * 60) * 10000000;
		}
		else
		{
			m_Delta.QuadPart = (LONGLONG)(m_TimeZone * 3600) * 10000000;
		}
	}
}
