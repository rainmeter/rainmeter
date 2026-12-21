// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "DateTimeParser.h"
#include "UnitTest.h"

#include <ctime>
#include "String.h"

namespace {

SYSTEMTIME Parse(UStringView value, UStringView format, UStringView locale = USTR("C"), DateTimeParser::MatchMode mode = DateTimeParser::MatchMode::Full)
{
	const auto result = DateTimeParser::Parse(value, format, locale, mode);
	Assert::IsTrue((bool)result);
	SYSTEMTIME time = {};
	Assert::IsTrue(FileTimeToSystemTime(&result.timestamp, &time) != FALSE);
	return time;
}

void AssertDate(const SYSTEMTIME& time, int year, int month, int day)
{
	Assert::AreEqual(year, (int)time.wYear);
	Assert::AreEqual(month, (int)time.wMonth);
	Assert::AreEqual(day, (int)time.wDay);
}

void AssertTime(const SYSTEMTIME& time, int hour, int minute, int second)
{
	Assert::AreEqual(hour, (int)time.wHour);
	Assert::AreEqual(minute, (int)time.wMinute);
	Assert::AreEqual(second, (int)time.wSecond);
}

void AssertError(UStringView value, UStringView format, DateTimeParser::ParseError error)
{
	const auto result = DateTimeParser::Parse(value, format, USTR("C"), DateTimeParser::MatchMode::Full);
	Assert::AreEqual((int)error, (int)result.error);
}

UString FormatTime(const WCHAR* format, const tm& value, const WCHAR* localeName = USTR("C"))
{
	_locale_t locale = _wcreate_locale(LC_TIME, localeName);
	Assert::IsTrue(locale != nullptr);
	WCHAR buffer[256] = {};
	const size_t length = _wcsftime_l(buffer, _countof(buffer), format, &value, locale);
	_free_locale(locale);
	Assert::IsTrue(length > 0);
	return UString(buffer, length);
}

}  // namespace

TEST_CLASS(Common_DateTimeParser_Test)
{
public:
	TEST_METHOD(TestCalendarDate)
	{
		AssertDate(Parse(USTR("2015-12-26"), USTR("%Y-%m-%d")), 2015, 12, 26);
	}

	TEST_METHOD(TestDateAliases)
	{
		AssertDate(Parse(USTR("12/26/15"), USTR("%D")), 2015, 12, 26);
		AssertDate(Parse(USTR("2015-12-26"), USTR("%F")), 2015, 12, 26);
	}

	TEST_METHOD(TestTimeAliases)
	{
		AssertTime(Parse(USTR("22:55"), USTR("%R")), 22, 55, 0);
		AssertTime(Parse(USTR("22:55:03"), USTR("%T")), 22, 55, 3);
	}

	TEST_METHOD(TestCenturyBeforeYear)
	{
		AssertDate(Parse(USTR("20 15-12-26"), USTR("%C %y-%m-%d")), 2015, 12, 26);
	}

	TEST_METHOD(TestCenturyAfterYear)
	{
		AssertDate(Parse(USTR("15 20-12-26"), USTR("%y %C-%m-%d")), 2015, 12, 26);
	}

	TEST_METHOD(TestTwoDigitYearPivot)
	{
		AssertDate(Parse(USTR("68-01-01"), USTR("%y-%m-%d")), 2068, 1, 1);
		AssertDate(Parse(USTR("69-01-01"), USTR("%y-%m-%d")), 1969, 1, 1);
	}

	TEST_METHOD(TestOrdinalDate)
	{
		AssertDate(Parse(USTR("2024 060"), USTR("%Y %j")), 2024, 2, 29);
		AssertDate(Parse(USTR("2023 365"), USTR("%Y %j")), 2023, 12, 31);
	}

	TEST_METHOD(TestOrdinalDateRejectsNonLeapDay)
	{
		AssertError(USTR("2023 366"), USTR("%Y %j"), DateTimeParser::ParseError::InvalidDate);
	}

	TEST_METHOD(TestIsoWeekDate)
	{
		AssertDate(Parse(USTR("2015-W53-7"), USTR("%G-W%V-%u")), 2016, 1, 3);
		AssertDate(Parse(USTR("2016-W01-1"), USTR("%G-W%V-%u")), 2016, 1, 4);
	}

	TEST_METHOD(TestTwoDigitIsoYear)
	{
		AssertDate(Parse(USTR("15-W53-7"), USTR("%g-W%V-%u")), 2016, 1, 3);
	}

	TEST_METHOD(TestIsoYearDefaultsToWeekOneMonday)
	{
		AssertDate(Parse(USTR("2016"), USTR("%G")), 2016, 1, 4);
	}

	TEST_METHOD(TestIsoWeekDefaultsToMonday)
	{
		AssertDate(Parse(USTR("2016-W01"), USTR("%G-W%V")), 2016, 1, 4);
	}

	TEST_METHOD(TestIsoWeekRejectsInvalidWeek53)
	{
		AssertError(USTR("2014-W53-1"), USTR("%G-W%V-%u"), DateTimeParser::ParseError::InvalidDate);
	}

	TEST_METHOD(TestSundayWeek)
	{
		AssertDate(Parse(USTR("2023 01 0"), USTR("%Y %U %w")), 2023, 1, 1);
	}

	TEST_METHOD(TestMondayWeek)
	{
		AssertDate(Parse(USTR("2023 01 1"), USTR("%Y %W %w")), 2023, 1, 2);
	}

	TEST_METHOD(TestWeekZero)
	{
		AssertDate(Parse(USTR("2022 00 6"), USTR("%Y %U %w")), 2022, 1, 1);
		AssertError(USTR("2022 00 0"), USTR("%Y %U %w"), DateTimeParser::ParseError::InvalidDate);
	}

	TEST_METHOD(TestConflictingCalendarAndOrdinalDate)
	{
		AssertError(USTR("2024-02-29 061"), USTR("%Y-%m-%d %j"), DateTimeParser::ParseError::InvalidDate);
	}

	TEST_METHOD(TestMatchingCalendarAndOrdinalDate)
	{
		AssertDate(Parse(USTR("2024-02-29 060"), USTR("%Y-%m-%d %j")), 2024, 2, 29);
	}

	TEST_METHOD(TestWeekdayNames)
	{
		AssertDate(Parse(USTR("Saturday 2015-12-26"), USTR("%A %Y-%m-%d")), 2015, 12, 26);
		AssertDate(Parse(USTR("sat 2015-12-26"), USTR("%a %Y-%m-%d")), 2015, 12, 26);
	}

	TEST_METHOD(TestConflictingWeekday)
	{
		AssertError(USTR("Monday 2015-12-26"), USTR("%A %Y-%m-%d"), DateTimeParser::ParseError::InvalidDate);
	}

	TEST_METHOD(TestMonthNames)
	{
		AssertDate(Parse(USTR("December 26 2015"), USTR("%B %d %Y")), 2015, 12, 26);
		AssertDate(Parse(USTR("dec 26 2015"), USTR("%h %d %Y")), 2015, 12, 26);
	}

	TEST_METHOD(TestGermanNames)
	{
		AssertDate(Parse(USTR("Samstag, 26. Dezember 2015"), USTR("%A, %d. %B %Y"), USTR("de-DE")), 2015, 12, 26);
	}

	TEST_METHOD(TestLocaleCompositeRoundTrips)
	{
		tm source = {};
		source.tm_year = 124;
		source.tm_mon = 1;
		source.tm_mday = 9;
		source.tm_hour = 13;
		source.tm_min = 4;
		source.tm_sec = 5;
		source.tm_wday = 5;

		AssertDate(Parse(FormatTime(USTR("%x"), source), USTR("%x")), 2024, 2, 9);
		AssertDate(Parse(FormatTime(USTR("%#x"), source), USTR("%#x")), 2024, 2, 9);
		AssertTime(Parse(FormatTime(USTR("%X"), source), USTR("%X")), 13, 4, 5);
		const SYSTEMTIME combined = Parse(FormatTime(USTR("%c"), source), USTR("%c"));
		AssertDate(combined, 2024, 2, 9);
		AssertTime(combined, 13, 4, 5);
		const SYSTEMTIME longCombined = Parse(FormatTime(USTR("%#c"), source), USTR("%#c"));
		AssertDate(longCombined, 2024, 2, 9);
		AssertTime(longCombined, 13, 4, 5);
		AssertTime(Parse(FormatTime(USTR("%r"), source), USTR("%r")), 13, 4, 5);
	}

	TEST_METHOD(TestLocalizedCompositeRoundTrips)
	{
		tm source = {};
		source.tm_year = 124;
		source.tm_mon = 1;
		source.tm_mday = 9;
		source.tm_hour = 13;
		source.tm_min = 4;
		source.tm_sec = 5;

		AssertDate(Parse(FormatTime(USTR("%x"), source, USTR("de-DE")), USTR("%x"), USTR("de-DE")), 2024, 2, 9);
		AssertTime(Parse(FormatTime(USTR("%X"), source, USTR("de-DE")), USTR("%X"), USTR("de-DE")), 13, 4, 5);
	}

	TEST_METHOD(TestUserDefaultLocaleFormats)
	{
		SYSTEMTIME source = {};
		source.wYear = 2024;
		source.wMonth = 2;
		source.wDay = 9;
		source.wHour = 13;
		source.wMinute = 4;
		source.wSecond = 5;
		WCHAR buffer[256] = {};

		Assert::IsTrue(GetDateFormat(LOCALE_USER_DEFAULT, 0, &source, nullptr, buffer, _countof(buffer)) > 0);
		AssertDate(Parse(buffer, USTR("%x"), USTR("local")), 2024, 2, 9);
		Assert::IsTrue(GetTimeFormat(LOCALE_USER_DEFAULT, 0, &source, nullptr, buffer, _countof(buffer)) > 0);
		const SYSTEMTIME parsedTime = Parse(buffer, USTR("%X"), USTR("local"));
		Assert::AreEqual(13, (int)parsedTime.wHour);
		Assert::AreEqual(4, (int)parsedTime.wMinute);
	}

	TEST_METHOD(TestTwelveHourTime)
	{
		AssertTime(Parse(USTR("12:05:09 AM"), USTR("%I:%M:%S %p")), 0, 5, 9);
		AssertTime(Parse(USTR("12:05:09 PM"), USTR("%I:%M:%S %p")), 12, 5, 9);
		AssertTime(Parse(USTR("PM 1:05:09"), USTR("%p %I:%M:%S")), 13, 5, 9);
	}

	TEST_METHOD(TestAmPmRequiresTwelveHourValue)
	{
		AssertError(USTR("PM"), USTR("%p"), DateTimeParser::ParseError::InvalidDate);
	}

	TEST_METHOD(TestConflictingHours)
	{
		AssertError(USTR("13 1 AM"), USTR("%H %I %p"), DateTimeParser::ParseError::InvalidDate);
	}

	TEST_METHOD(TestPaddingModifiers)
	{
		const SYSTEMTIME time = Parse(USTR("2024-2-9 3:4:5"), USTR("%#Y-%#m-%#d %#H:%#M:%#S"));
		AssertDate(time, 2024, 2, 9);
		AssertTime(time, 3, 4, 5);
	}

	TEST_METHOD(TestAlternativeModifiersInCLocale)
	{
		AssertDate(Parse(USTR("20 24-02-09"), USTR("%EC %Ey-%Om-%Od")), 2024, 2, 9);
		AssertTime(Parse(USTR("3:4:5"), USTR("%OH:%OM:%OS")), 3, 4, 5);
	}

	TEST_METHOD(TestRemainingHashModifiers)
	{
		AssertDate(Parse(USTR("24 60"), USTR("%#y %#j")), 2024, 2, 29);
		AssertTime(Parse(USTR("1 PM"), USTR("%#I %p")), 13, 0, 0);
		AssertDate(Parse(USTR("2023 1 0"), USTR("%Y %#U %#w")), 2023, 1, 1);
		AssertDate(Parse(USTR("2023 1 1"), USTR("%Y %#W %w")), 2023, 1, 2);
	}

	TEST_METHOD(TestRemainingAlternativeModifiers)
	{
		AssertDate(Parse(USTR("24-2- 9"), USTR("%Oy-%Om-%Oe")), 2024, 2, 9);
		AssertTime(Parse(USTR("1 PM"), USTR("%OI %p")), 13, 0, 0);
	}

	TEST_METHOD(TestAllAlternativeWeekModifiers)
	{
		AssertDate(Parse(USTR("2023 01 1"), USTR("%Y %OW %Ou")), 2023, 1, 2);
		AssertDate(Parse(USTR("2023 01 0"), USTR("%Y %OU %Ow")), 2023, 1, 1);
		AssertDate(Parse(USTR("2016 01 1"), USTR("%G %OV %Ou")), 2016, 1, 4);
	}

	TEST_METHOD(TestSpacePaddedDay)
	{
		AssertDate(Parse(USTR("2024-02- 9"), USTR("%Y-%m-%e")), 2024, 2, 9);
	}

	TEST_METHOD(TestWhitespaceDirectives)
	{
		AssertDate(Parse(USTR("2024\r\n\t02 09"), USTR("%Y%n%m%t%d")), 2024, 2, 9);
	}

	TEST_METHOD(TestWhitespaceUsesConfiguredLocale)
	{
		AssertDate(Parse(USTR("2024\v02\v09"), USTR("%Y %m %d"), USTR("C")), 2024, 2, 9);
	}

	TEST_METHOD(TestNumericDirectivesSkipLeadingWhitespace)
	{
		AssertDate(Parse(USTR(" \t2024- \r\n02- 09"), USTR("%Y-%m-%d")), 2024, 2, 9);
	}

	TEST_METHOD(TestLiteralsAreCaseSensitive)
	{
		AssertError(USTR("T2024"), USTR("t%Y"), DateTimeParser::ParseError::InputMismatch);
	}

	TEST_METHOD(TestEmptyInputMatchesWhitespaceOnlyFormat)
	{
		AssertDate(Parse(USTR(""), USTR(" \t\r\n")), 1900, 1, 1);
	}

	TEST_METHOD(TestPercentLiteral)
	{
		AssertDate(Parse(USTR("2024%02%09"), USTR("%Y%%%m%%%d")), 2024, 2, 9);
	}

	TEST_METHOD(TestPrefixMode)
	{
		const auto result = DateTimeParser::Parse(USTR("2024-02-09 trailing"), USTR("%F"), USTR("C"));
		Assert::IsTrue((bool)result);
		Assert::AreEqual((size_t)10, result.consumed);
	}

	TEST_METHOD(TestFullModeAllowsTrailingWhitespace)
	{
		Parse(USTR("2024-02-09 \r\n"), USTR("%F"));
	}

	TEST_METHOD(TestFullModeRejectsTrailingText)
	{
		AssertError(USTR("2024-02-09 trailing"), USTR("%F"), DateTimeParser::ParseError::InputMismatch);
	}

	TEST_METHOD(TestUtcOffsetMovesToUtc)
	{
		const SYSTEMTIME time = Parse(USTR("2024-01-01 01:30 +0200"), USTR("%F %R %z"));
		AssertDate(time, 2023, 12, 31);
		AssertTime(time, 23, 30, 0);
	}

	TEST_METHOD(TestNegativeUtcOffsetMovesToUtc)
	{
		const SYSTEMTIME time = Parse(USTR("2024-01-01 22:30 -0500"), USTR("%F %R %z"));
		AssertDate(time, 2024, 1, 2);
		AssertTime(time, 3, 30, 0);
	}

	TEST_METHOD(TestUtcZoneName)
	{
		const SYSTEMTIME time = Parse(USTR("2024-01-01 22:30 UTC"), USTR("%F %R %Z"));
		AssertDate(time, 2024, 1, 1);
		AssertTime(time, 22, 30, 0);
	}

	TEST_METHOD(TestUnknownTimeZone)
	{
		AssertError(USTR("2024-01-01 Nowhere Time"), USTR("%F %Z"), DateTimeParser::ParseError::InvalidTimeZone);
	}

	TEST_METHOD(TestMalformedUtcOffset)
	{
		AssertError(USTR("2024-01-01 +2460"), USTR("%F %z"), DateTimeParser::ParseError::InputMismatch);
		AssertError(USTR("2024-01-01 +010"), USTR("%F %z"), DateTimeParser::ParseError::InputMismatch);
	}

	TEST_METHOD(TestInvalidRanges)
	{
		AssertError(USTR("2024-13-01"), USTR("%F"), DateTimeParser::ParseError::InputMismatch);
		AssertError(USTR("24:00:00"), USTR("%T"), DateTimeParser::ParseError::InputMismatch);
		AssertError(USTR("23:60:00"), USTR("%T"), DateTimeParser::ParseError::InputMismatch);
		AssertError(USTR("23:59:60"), USTR("%T"), DateTimeParser::ParseError::InputMismatch);
	}

	TEST_METHOD(TestLeapSecondIsRejected)
	{
		AssertError(USTR("60"), USTR("%S"), DateTimeParser::ParseError::InputMismatch);
	}

	TEST_METHOD(TestInvalidCalendarDate)
	{
		AssertError(USTR("2023-02-29"), USTR("%F"), DateTimeParser::ParseError::InvalidDate);
		AssertError(USTR("2024-04-31"), USTR("%F"), DateTimeParser::ParseError::InvalidDate);
	}

	TEST_METHOD(TestInvalidFormat)
	{
		AssertError(USTR("2024"), USTR("%Q"), DateTimeParser::ParseError::InvalidFormat);
		AssertError(USTR("2024"), USTR("%Ed"), DateTimeParser::ParseError::InvalidFormat);
		AssertError(USTR("2024"), USTR("%#B"), DateTimeParser::ParseError::InvalidFormat);
	}

	TEST_METHOD(TestUnsupportedAndIllegalModifiersAreRejected)
	{
		AssertError(USTR("2024"), USTR("%QY"), DateTimeParser::ParseError::InvalidFormat);
		AssertError(USTR("December"), USTR("%OB"), DateTimeParser::ParseError::InvalidFormat);
	}

	TEST_METHOD(TestInvalidLocale)
	{
		const auto result = DateTimeParser::Parse(USTR("2024"), USTR("%Y"), USTR("@"));
		Assert::AreEqual((int)DateTimeParser::ParseError::InvalidLocale, (int)result.error);
	}

	TEST_METHOD(TestLegacyLocaleSpellingIsAccepted)
	{
		AssertDate(Parse(USTR("12/26/15"), USTR("%x"), USTR("English_United States.1252")), 2015, 12, 26);
	}

	TEST_METHOD(TestDefaultComponents)
	{
		const SYSTEMTIME time = Parse(USTR("03:04:05"), USTR("%T"));
		AssertDate(time, 1900, 1, 1);
		AssertTime(time, 3, 4, 5);
	}

	TEST_METHOD(TestRepeatedMatchingField)
	{
		AssertDate(Parse(USTR("2024 2024-02-09"), USTR("%Y %Y-%m-%d")), 2024, 2, 9);
	}

	TEST_METHOD(TestRepeatedConflictingField)
	{
		AssertError(USTR("2023 2024-02-09"), USTR("%Y %Y-%m-%d"), DateTimeParser::ParseError::InputMismatch);
	}
};
