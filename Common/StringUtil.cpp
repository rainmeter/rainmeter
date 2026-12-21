// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "StringUtil.h"

#include <algorithm>
#include <cwctype>

namespace {

// Is the character a end of sentence punctuation character?
// English only?
bool IsEOSPunct(UChar ch)
{
	return ch == '?' || ch == '!' || ch == '.';
}

}

namespace StringUtil {

CharClass ClassifyChar(UChar ch)
{
	// GetStringTypeW recognizes Unicode characters independently of the process locale.
	WORD type = 0;
	if (!GetStringTypeW(CT_CTYPE1, &ch, 1, &type)) return CharClass::Punctuation;

	if ((type & C1_SPACE) != 0) return CharClass::Space;
	if ((type & (C1_ALPHA | C1_DIGIT)) != 0 || ch == USTR('_')) return CharClass::Word;
	return CharClass::Punctuation;
}

bool EqualsOrdinalIgnoreCase(UStringView left, UStringView right)
{
	if (left.empty() || right.empty()) return left.empty() && right.empty();
	if (left.size() > INT_MAX || right.size() > INT_MAX) return false;

	return CompareStringOrdinal(left.data(), (int)left.size(), right.data(), (int)right.size(), TRUE) == CSTR_EQUAL;
}

std::string Narrow(const WCHAR* str, int strLen, int cp)
{
	std::string narrowStr;

	if (str && *str)
	{
		if (strLen == -1)
		{
			strLen = (int)wcslen(str);
		}

		int bufLen = WideCharToMultiByte(cp, 0, str, strLen, nullptr, 0, nullptr, nullptr);
		if (bufLen > 0)
		{
			narrowStr.resize(bufLen);
			WideCharToMultiByte(cp, 0, str, strLen, &narrowStr[0], bufLen, nullptr, nullptr);
		}
	}
	return narrowStr;
}

UString Widen(const char* str, int strLen, int cp)
{
	UString wideStr;

	if (str && *str)
	{
		if (strLen == -1)
		{
			strLen = (int)strlen(str);
		}

		int bufLen = MultiByteToWideChar(cp, 0, str, strLen, nullptr, 0);
		if (bufLen > 0)
		{
			wideStr.resize(bufLen);
			MultiByteToWideChar(cp, 0, str, strLen, &wideStr[0], bufLen);
		}
	}
	return wideStr;
}

void ToLowerCase(WCHAR* str, size_t count)
{
	LCMapString(LOCALE_USER_DEFAULT, LCMAP_LOWERCASE, str, (int)count, str, (int)count);
}

void ToUpperCase(WCHAR* str, size_t count)
{
	LCMapString(LOCALE_USER_DEFAULT, LCMAP_UPPERCASE, str, (int)count, str, (int)count);
}

void ToProperCase(WCHAR* str, size_t count)
{
	LCMapString(LOCALE_USER_DEFAULT, LCMAP_TITLECASE, str, (int)count, str, (int)count);
}

void ToSentenceCase(WCHAR* str, size_t count)
{
	if (count == 0) return;

	ToLowerCase(str, count);
	bool isCapped = false;

	for (size_t i = 0; i < count; ++i)
	{
		if (IsEOSPunct(str[i])) isCapped = false;

		if (!isCapped && iswalpha(str[i]) != 0)
		{
			LCMapString(LOCALE_USER_DEFAULT, LCMAP_UPPERCASE, &str[i], 1, &str[i], 1);
			isCapped = true;
		}
	}
}

void EncodeUrl(UString& str, bool doReserved, size_t start, size_t length)
{
	if (start >= str.size()) return;

	length = (std::min)(length, str.size() - start);
	static const std::string unreserved = "0123456789-.ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcedefghijklmnopqrstuvwxyz~";
	std::string utf8 = NarrowUTF8(str.c_str() + start, (int)length);
	for (size_t pos = 0; pos < utf8.size(); ++pos)
	{
		UCHAR ch = utf8[pos];
		if ((ch <= 0x20 || ch >= 0x7F) ||                              // control characters and non-ascii (includes space)
			(doReserved && unreserved.find(ch) == std::string::npos))  // any character other than unreserved characters
		{
			char buffer[3];
			_snprintf_s(buffer, _countof(buffer), "%.2X", ch);
			utf8[pos] = USTR('%');
			utf8.insert(pos + 1, buffer);
			pos += 2;
		}
	}
	str.replace(start, length, WidenUTF8(utf8));
}

UString TruncateWithEllipsis(UStringView str, size_t maxLength)
{
	if (str.length() <= maxLength)
	{
		return UString(str);
	}

	if (!maxLength) return {};

	UString truncated;
	truncated.reserve(maxLength);
	truncated.assign(str.substr(0, maxLength - 1));
	truncated += USTR("\u2026");
	return truncated;
}

struct IsEqualCaseInsensitive
{
	IsEqualCaseInsensitive() {}
	bool operator()(UChar ch1, UChar ch2) { return std::toupper(ch1) == std::toupper(ch2); }
};

std::size_t CaseInsensitiveFind(const UString& str1, const UString& str2)
{
	const auto iter = std::search(str1.begin(), str1.end(), str2.begin(), str2.end(), IsEqualCaseInsensitive());
	if (iter != str1.end())
	{
		return (iter - str1.begin());
	}

	return -1; // not found
}

}  // namespace StringUtil
