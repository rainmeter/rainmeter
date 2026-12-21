// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "String.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <cstdint>

using BYTE = uint8_t;
using WORD = uint16_t;
using DWORD = uint32_t;
using LONG = int32_t;
using LONGLONG = int64_t;
using ULONGLONG = uint64_t;
using UINT = uint32_t;
using UINT32 = uint32_t;
using INT = int;
using FLOAT = float;
using WCHAR = UChar;
using LPCWSTR = const WCHAR*;
using LPWSTR = WCHAR*;
using LPCTSTR = LPCWSTR;
using LPTSTR = LPWSTR;

struct LARGE_INTEGER
{
	LONGLONG QuadPart;
};

struct POINT
{
	LONG x;
	LONG y;
};

struct SIZE
{
	LONG cx;
	LONG cy;
};

struct RECT
{
	LONG left;
	LONG top;
	LONG right;
	LONG bottom;
};
#endif  // _WIN32
