// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Logger.h"
#include "MeasureTime.h"
#include "../Common/TimeUtil.h"
#include "../Common/StringUtil.h"
#include <cfloat>
#include <cmath>
#include <ctime>
#include "Skin.h"
#ifdef _WIN32
#include "Rainmeter.h"
#include "../Common/DateTimeParser.h"
#else
static constexpr size_t MAX_LINE_LENGTH = 4096;
#endif

MeasureTime::MeasureTime(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_FormatLocale(nullptr),
	m_Delta(),
	m_Time(),
	m_TimeStamp(-1.0),
	m_TimeStampType(INVALID),
	m_TimeZone(c_LocalTimeZone),
	m_DaylightSavingTime(true)
{
}

MeasureTime::~MeasureTime()
{
	FreeLocale();
}

void MeasureTime::FreeLocale()
{
	if (m_FormatLocale)
	{
#ifdef _WIN32
		_free_locale(m_FormatLocale);
#else
		freelocale(m_FormatLocale);
#endif
		m_FormatLocale = nullptr;
	}
}

#ifndef _WIN32
void MeasureTime::FillCurrentTime()
{
	if (m_TimeStampType == INVALID)
	{
		UpdateDelta();
		m_Time.QuadPart = TimeUtil::Now() + m_Delta.QuadPart;
		return;
	}

	if (m_TimeStampType == FIXED)
	{
		m_Time.QuadPart = (LONGLONG)(m_TimeStamp * TimeUtil::TicksPerSecond);
	}
}

size_t MeasureTime::TimeToString(WCHAR* buffer, size_t size)
{
	std::tm today = {};
	// Preserve the local zone name and DST flag for %Z and %z.
	if (m_TimeStampType == INVALID && m_TimeZone == c_LocalTimeZone)
	{
		const std::time_t utc = (m_Time.QuadPart - m_Delta.QuadPart - TimeUtil::UnixEpoch) / TimeUtil::TicksPerSecond;
		if (!localtime_r(&utc, &today)) return 0;
	}
	else
	{
		if (!TimeUtil::ToCalendarTime(m_Time.QuadPart, today)) return 0;
	}

	const WCHAR* format = m_Format.empty() ? USTR("%H:%M:%S") : m_Format.c_str();
	const bool localeTime = _wcsicmp(format, USTR("locale-time")) == 0;
	const bool localeDate = _wcsicmp(format, USTR("locale-date")) == 0;
	if (localeTime) format = USTR("%X");
	if (localeDate) format = USTR("%x");
	const UStringView view(format);
	const std::wstring wideFormat(view.begin(), view.end());
	std::wstring wideBuffer(size, L'\0');
	const size_t wideLength = m_FormatLocale ?
		wcsftime_l(wideBuffer.data(), size, wideFormat.c_str(), &today, m_FormatLocale) :
		std::wcsftime(wideBuffer.data(), size, wideFormat.c_str(), &today);
	size_t length = 0;
	for (size_t i = 0; i < wideLength; ++i)
	{
		const uint32_t ch = (uint32_t)wideBuffer[i];
		if (ch <= 0xFFFF)
		{
			if (length + 1 >= size) return 0;
			buffer[length++] = (UChar)ch;
		}
		else
		{
			if (length + 2 >= size) return 0;
			buffer[length++] = (UChar)(0xD800 + ((ch - 0x10000) >> 10));
			buffer[length++] = (UChar)(0xDC00 + ((ch - 0x10000) & 0x3FF));
		}
	}
	if (size) buffer[length] = 0;
	return length;
}

void MeasureTime::UpdateValue()
{
	FillCurrentTime();

	if (!m_Format.empty())
	{
		WCHAR buffer[MAX_LINE_LENGTH];
		m_Value = TimeToString(buffer, MAX_LINE_LENGTH) ? wcstod(buffer, nullptr) : 0.0;
	}
	else
	{
		m_Value = (double)(m_Time.QuadPart / TimeUtil::TicksPerSecond);
	}
}

std::optional<UStringView> MeasureTime::GetStringValue()
{
	static WCHAR buffer[MAX_LINE_LENGTH];
	const size_t length = TimeToString(buffer, MAX_LINE_LENGTH);
	return CheckSubstitute(UStringView(buffer, length));
}

#endif

void MeasureTime::ReadOptions(ConfigParser::OptionReader& reader)
{
	auto& parser = m_Skin->GetParser();
#ifdef _WIN32
	auto ParseYear = [&](UString year, size_t pos) -> void
	{
		year = year.substr(pos);
		m_TimeStamp = parser.ParseDouble(year.c_str(), DBL_MIN);
	};

#endif
	Measure::ReadOptions(reader);

	reader.ReadString<"Format">(m_Format, USTR(""));

	UString timeStamp = reader.ReadString<"TimeStamp">(USTR("-1"));
#ifdef _WIN32
	if (wcsncmp(timeStamp.c_str(), USTR("DSTStart"), 8) == 0)
	{
		m_TimeStampType = DST_START;
		ParseYear(timeStamp, 8);
	}
	else if (wcsncmp(timeStamp.c_str(), USTR("DSTEnd"), 6) == 0)
	{
		m_TimeStampType = DST_END;
		ParseYear(timeStamp, 6);
	}
	else if (_wcsicmp(timeStamp.c_str(), USTR("DSTNextStart")) == 0)
	{
		m_TimeStampType = DST_NEXT_START;
		m_TimeStamp = DBL_MIN;
	}
	else if (_wcsicmp(timeStamp.c_str(), USTR("DSTNextEnd")) == 0)
	{
		m_TimeStampType = DST_NEXT_END;
		m_TimeStamp = DBL_MIN;
	}
#else
	if (timeStamp.starts_with(USTR("DST")))
	{
		LogWarningF(this, USTR("DST transition timestamps are unsupported"));
		m_TimeStampType = FIXED;
		m_TimeStamp = 0;
	}
#endif
	else
	{
		UString tsformat = reader.ReadString<"TimeStampFormat">(USTR(""));
		if (tsformat.empty())
		{
			m_TimeStamp = parser.ParseDouble(timeStamp.c_str(), -1.0);
#ifndef _WIN32
			if (!std::isfinite(m_TimeStamp) || m_TimeStamp >= (double)INT64_MAX / TimeUtil::TicksPerSecond) m_TimeStamp = -1.0;
#endif
			if (m_TimeStamp < 0.0)
			{
				// |TimeStamp| is invalid, measure returns the current time
				m_TimeStampType = INVALID;

				const WCHAR* timezone = reader.ReadString<"TimeZone">(USTR("local")).c_str();
				if (_wcsicmp(USTR("local"), timezone) == 0)
				{
					m_TimeZone = c_LocalTimeZone;
				}
				else
				{
					m_TimeZone = parser.ParseDouble(timezone, 0.0);
#ifndef _WIN32
					if (!std::isfinite(m_TimeZone) || std::abs(m_TimeZone) >= (double)INT64_MAX / TimeUtil::TicksPerSecond / 3600) m_TimeZone = 0;
#endif
					m_DaylightSavingTime = reader.ReadBool<"DaylightSavingTime">(true);
				}

				UpdateDelta();
			}
			else
			{
				// |TimeStamp| is a Windows timestamp
				m_TimeStampType = FIXED;
			}
		}
		else
		{
#ifdef _WIN32
			// The |TimeStamp| is formatted, parse it and convert to a Windows timestamp
			m_TimeStampType = FIXED;

			bool useSystemLocale = false;
			if (StringUtil::EqualsIgnoreCase(tsformat, USTR("locale-date")))
			{
				tsformat = USTR("%x");
				useSystemLocale = true;
			}
			else if (StringUtil::EqualsIgnoreCase(tsformat, USTR("locale-time")))
			{
				tsformat = USTR("%X");
				useSystemLocale = true;
			}

			const auto& configuredLocale = reader.ReadString<"TimeStampLocale">(USTR("C"));
			const UStringView locale = useSystemLocale ? USTR("local") : UStringView(configuredLocale);
			const auto result = DateTimeParser::Parse(timeStamp, tsformat, locale);
			if (!result)
			{
				switch (result.error)
				{
				case DateTimeParser::ParseError::InvalidLocale:
					LogErrorF(this, USTR("Invalid TimeStampLocale: %s"), configuredLocale.c_str());
					break;
				case DateTimeParser::ParseError::InvalidTimeZone:
					LogErrorF(this, USTR("Invalid time zone in TimeStamp: %s"), timeStamp.c_str());
					break;
				case DateTimeParser::ParseError::InvalidDate:
					LogErrorF(this, USTR("Parsing error: %s"), tsformat.c_str());
					break;
				default:
					LogErrorF(this, USTR("Invalid TimeStampFormat: %s"), tsformat.c_str());
					break;
				}

				m_TimeStamp = 0;
			}
			else
			{
				LARGE_INTEGER timestamp = {};
				timestamp.HighPart = result.timestamp.dwHighDateTime;
				timestamp.LowPart = result.timestamp.dwLowDateTime;
				m_TimeStamp = (double)(timestamp.QuadPart / 10000000);
			}
#else
			LogWarningF(this, USTR("TimeStampFormat is unsupported"));
			m_TimeStampType = FIXED;
			m_TimeStamp = 0;
#endif
		}
	}

	// Format locale
	FreeLocale();
	const WCHAR* formatLocale = reader.ReadString<"FormatLocale">(USTR("")).c_str();
#ifdef _WIN32
	if (*formatLocale)
	{
		if (_wcsicmp(formatLocale, USTR("local")) == 0)
		{
			// An empty string represents the user's locale, instead of the default "C" locale.
			m_FormatLocale = _wcreate_locale(LC_TIME, USTR(""));
		}
		else
		{
			m_FormatLocale = _wcreate_locale(LC_TIME, formatLocale);
		}

		if (!m_FormatLocale)
		{
			LogErrorF(this, USTR("Invalid FormatLocale: %s"), formatLocale);
		}
	}

#else
	if (*formatLocale || StringUtil::EqualsIgnoreCase(m_Format, USTR("locale-date")) || StringUtil::EqualsIgnoreCase(m_Format, USTR("locale-time")))
	{
		UStringView locale(formatLocale);
		if (StringUtil::EqualsIgnoreCase(locale, USTR("local"))) locale = {};
		const std::string name(locale.begin(), locale.end());
		m_FormatLocale = newlocale(LC_TIME_MASK, name.c_str(), nullptr);
		if (!m_FormatLocale) LogWarningF(this, USTR("Invalid FormatLocale"));
	}

#endif
	if (!m_Initialized) FillCurrentTime();
}

#ifndef _WIN32
void MeasureTime::UpdateDelta()
{
	if (m_TimeZone == c_LocalTimeZone)
	{
		m_Delta.QuadPart = TimeUtil::LocalOffset();
	}
	else
	{
		m_Delta.QuadPart = (LONGLONG)(m_TimeZone * 3600) * TimeUtil::TicksPerSecond;
		if (m_DaylightSavingTime) m_Delta.QuadPart += TimeUtil::DaylightOffset();
	}
}
#endif
