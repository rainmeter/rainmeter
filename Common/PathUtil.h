// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <Windows.h>
#include "String.h"

namespace PathUtil {

bool IsSeparator(WCHAR ch);

bool IsDotOrDotDot(const WCHAR* path);

bool IsUNC(const UString& path);

bool IsAbsolute(const UString& path);

void AppendBackslashIfMissing(UString& path);

void RemoveLeadingBackslash(UString& path);

void RemoveTrailingBackslash(UString& path);

void RemoveLeadingAndTrailingBackslash(UString& path);

UString GetFolderFromFilePath(const UString& filePath);

UStringView GetFileNameWithoutExtension(UStringView path);

UString GetVolume(const UString& path);

void ExpandEnvironmentVariables(UString& strPath, UString::size_type start = 0);

}  // namespace PathUtil
