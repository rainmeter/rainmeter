// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "String.h"
#include <cwchar>
#include <cwctype>

#ifndef _WIN32
inline size_t wcslen(const UChar* str)
{
	return UStringView(str).size();
}

inline int wcscmp(const UChar* left, const UChar* right)
{
	return UStringView(left).compare(UStringView(right));
}

inline int wcsncmp(const UChar* left, const UChar* right, size_t length)
{
	for (; length && *left && *left == *right; --length, ++left, ++right) {}
	return length ? (int)*left - (int)*right : 0;
}

inline int _wcsnicmp(const UChar* left, const UChar* right, size_t length)
{
	for (; length; --length, ++left, ++right)
	{
		const int difference = (int)std::towlower(*left) - (int)std::towlower(*right);
		if (difference || !*left || !*right) return difference;
	}

	return 0;
}

inline int _wcsicmp(const UChar* left, const UChar* right)
{
	return _wcsnicmp(left, right, std::numeric_limits<size_t>::max());
}

inline UChar* _wcsupr(UChar* str)
{
	for (auto* ch = str; *ch; ++ch) *ch = (UChar)std::towupper(*ch);
	return str;
}

// The C library parses 32-bit wide strings on macOS. Numeric parsing consumes
// the same number of code units when each UTF-16 code unit is widened.
template<typename T, typename... Args>
T ParseWideNumber(const UChar* str, UChar** end, T (*parse)(const wchar_t*, wchar_t**, Args...), Args... args)
{
	const UStringView view(str);
	const std::wstring wide(view.begin(), view.end());
	wchar_t* wideEnd = nullptr;
	const T value = parse(wide.c_str(), end ? &wideEnd : nullptr, args...);
	if (end) *end = (UChar*)str + (wideEnd - wide.c_str());
	return value;
}

inline double wcstod(const UChar* str, UChar** end) { return ParseWideNumber(str, end, std::wcstod); }
inline long wcstol(const UChar* str, UChar** end, int base) { return ParseWideNumber(str, end, std::wcstol, base); }
inline unsigned long wcstoul(const UChar* str, UChar** end, int base) { return ParseWideNumber(str, end, std::wcstoul, base); }
inline long long wcstoll(const UChar* str, UChar** end, int base) { return ParseWideNumber(str, end, std::wcstoll, base); }
inline unsigned long long wcstoull(const UChar* str, UChar** end, int base) { return ParseWideNumber(str, end, std::wcstoull, base); }
#endif
