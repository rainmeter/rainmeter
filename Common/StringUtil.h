// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "String.h"
#include "WinTypes.h"
#include "WideString.h"
#include <string>
#include <string_view>

#ifdef _WIN32
#include "StringBuffer.h"
#endif  // _WIN32

namespace StringUtil {

#ifdef _WIN32
std::string Narrow(const WCHAR* str, int strLen = -1, int cp = CP_ACP);
inline std::string Narrow(const UString& str, int cp = CP_ACP) { return Narrow(str.c_str(), (int)str.length(), cp); }

inline std::string NarrowUTF8(const WCHAR* str, int strLen = -1) { return Narrow(str, strLen, CP_UTF8); }
inline std::string NarrowUTF8(const UString& str) { return Narrow(str.c_str(), (int)str.length(), CP_UTF8); }

UString Widen(const char* str, int strLen = -1, int cp = CP_ACP);
inline UString Widen(const std::string& str, int cp = CP_ACP) { return Widen(str.c_str(), (int)str.length(), cp); }

inline UString WidenUTF8(const char* str, int strLen = -1) { return Widen(str, strLen, CP_UTF8); }
inline UString WidenUTF8(const std::string& str) { return Widen(str.c_str(), (int)str.length(), CP_UTF8); }

// These convert into a caller-provided buffer, which avoids the heap allocation entirely as long
// as the result fits inline. They also convert straight into the buffer instead of measuring the
// result first, so the common case walks the input only once.
template<size_t N>
void Narrow(const WCHAR* str, int strLen, int cp, StringBuffer<char, N>& out)
{
	if (!str || strLen == 0 || !*str)
	{
		out.SetLength(0);
		return;
	}

	if (strLen == -1) strLen = (int)wcslen(str);

	char* buffer = out.Reserve(out.capacity());
	int bufLen = WideCharToMultiByte(cp, 0, str, strLen, buffer, (int)out.capacity(), nullptr, nullptr);
	if (bufLen == 0 && GetLastError() == ERROR_INSUFFICIENT_BUFFER)
	{
		bufLen = WideCharToMultiByte(cp, 0, str, strLen, nullptr, 0, nullptr, nullptr);
		buffer = bufLen > 0 ? out.Reserve((size_t)bufLen) : nullptr;
		bufLen = buffer ? WideCharToMultiByte(cp, 0, str, strLen, buffer, bufLen, nullptr, nullptr) : 0;
	}

	out.SetLength(bufLen > 0 ? (size_t)bufLen : 0);
}

template<size_t N>
void NarrowUTF8(const WCHAR* str, int strLen, StringBuffer<char, N>& out) { Narrow(str, strLen, CP_UTF8, out); }

template<size_t N>
void Widen(const char* str, int strLen, int cp, StringBuffer<WCHAR, N>& out)
{
	if (!str || strLen == 0 || !*str)
	{
		out.SetLength(0);
		return;
	}

	if (strLen == -1) strLen = (int)strlen(str);

	WCHAR* buffer = out.Reserve(out.capacity());
	int bufLen = MultiByteToWideChar(cp, 0, str, strLen, buffer, (int)out.capacity());
	if (bufLen == 0 && GetLastError() == ERROR_INSUFFICIENT_BUFFER)
	{
		bufLen = MultiByteToWideChar(cp, 0, str, strLen, nullptr, 0);
		buffer = bufLen > 0 ? out.Reserve((size_t)bufLen) : nullptr;
		bufLen = buffer ? MultiByteToWideChar(cp, 0, str, strLen, buffer, bufLen) : 0;
	}

	out.SetLength(bufLen > 0 ? (size_t)bufLen : 0);
}

template<size_t N>
void WidenUTF8(const char* str, int strLen, StringBuffer<WCHAR, N>& out) { Widen(str, strLen, CP_UTF8, out); }
#endif  // _WIN32

inline bool EqualsIgnoreCase(UStringView str, UStringView other)
{
	return str.length() == other.length() && _wcsnicmp(str.data(), other.data(), other.length()) == 0;
}

enum class CharClass
{
	Space,
	Word,
	Punctuation
};

CharClass ClassifyChar(UChar ch);

inline bool IsHighSurrogate(UChar ch) { return ch >= 0xD800 && ch <= 0xDBFF; }
inline bool IsLowSurrogate(UChar ch) { return ch >= 0xDC00 && ch <= 0xDFFF; }

bool EqualsOrdinalIgnoreCase(UStringView left, UStringView right);

inline bool ConsumePrefixIgnoreCase(UStringView& str, UStringView prefix)
{
	if (prefix.empty()) return true;
	if (!EqualsIgnoreCase(str.substr(0, prefix.length()), prefix)) return false;

	str.remove_prefix(prefix.length());
	return true;
}

inline UStringView StripLeadingAndTrailingQuotes(UStringView str, bool single = false)
{
	if (str.size() > 1)
	{
		WCHAR first = str.front();
		WCHAR last = str.back();
		if ((first == USTR('"') && last == USTR('"')) ||				// "some string"
			(single && first == USTR('\'') && last == USTR('\'')))	// 'some string'
		{
			str.remove_prefix(1);
			str.remove_suffix(1);
		}
	}
	return str;
}

inline bool ToUpperCase(UStringView str, WCHAR* dstBuffer, size_t dstCount)
{
	if (dstCount <= str.length()) return false;
	for (size_t i = 0; i < str.length(); ++i)
	{
		WCHAR ch = str[i];
		if (ch >= USTR('a') && ch <= USTR('z')) ch = (WCHAR)(ch - 0x20);
		dstBuffer[i] = ch;
	}
	dstBuffer[str.length()] = USTR('\0');
	return true;
}

// These convert |count| characters starting at |str| in place. The conversions never change the
// length of the text, so they can be applied to a part of a larger string.
void ToLowerCase(WCHAR* str, size_t count);
void ToUpperCase(WCHAR* str, size_t count);
void ToProperCase(WCHAR* str, size_t count);

inline void ToLowerCase(UString& str) { ToLowerCase(str.data(), str.length()); }
inline void ToUpperCase(UString& str) { ToUpperCase(str.data(), str.length()); }
inline void ToProperCase(UString& str) { ToProperCase(str.data(), str.length()); }
#ifdef _WIN32
void ToSentenceCase(WCHAR* str, size_t count);
inline void ToSentenceCase(UString& str) { ToSentenceCase(str.data(), str.length()); }
#endif  // _WIN32

inline void EscapeRegExp(UString& str)
{
	size_t start = 0;
	while ((start = str.find_first_of(USTR("\\^$|()[{.+*?"), start)) != UString::npos)
	{
		str.insert(start, USTR("\\"));
		start += 2;
	}
}

#ifdef _WIN32
void EncodeUrl(UString& str, bool doReserved = true, size_t start = 0, size_t length = UString::npos);

UString TruncateWithEllipsis(UStringView str, size_t maxLength);

// Case insensitive find function for std::string and UString.
// Modified from http://stackoverflow.com/questions/3152241/case-insensitive-stdstring-find#3152296
std::size_t CaseInsensitiveFind(const UString& str1, const UString& str2);
#endif  // _WIN32

}  // namespace StringUtil
