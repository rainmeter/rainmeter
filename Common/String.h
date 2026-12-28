// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <charconv>
#include <concepts>
#include <limits>
#include <string>
#include <string_view>

// Use UTF-16 on both Windows and macOS. Windows uses 16-bit wchar_t for its APIs,
// while macOS uses 32-bit wchar_t, so we use char16_t there instead.
#ifdef _WIN32
using UChar = wchar_t;
#define USTR_IMPL(x) L##x
#else
using UChar = char16_t;
#define USTR_IMPL(x) u##x
#endif

// Give string and character literals the same type as UChar on each platform.
#define USTR(x) USTR_IMPL(x)

using UString = std::basic_string<UChar>;
using UStringView = std::basic_string_view<UChar>;

static_assert(sizeof(UChar) == 2);

template<std::integral T>
UString ToUString(T value)
{
	char buffer[std::numeric_limits<T>::digits10 + 3];
	const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);
	return UString(buffer, result.ptr);
}
