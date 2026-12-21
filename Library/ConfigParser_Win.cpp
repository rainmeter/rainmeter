// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "../Common/PathUtil.h"
#include "../Common/StringUtil.h"
#include "ConfigParser.h"
#include "Logger.h"
#include "Rainmeter.h"
#include "Util.h"
#include "resource.h"

UString ConfigParser::GetFolder(const UString& path)
{
	return PathUtil::GetFolderFromFilePath(path);
}

bool ConfigParser::IsAbsolute(const UString& path)
{
	return PathUtil::IsAbsolute(path);
}

void ConfigParser::ReportIncludeLoop(const UString&)
{
	GetRainmeter().ShowMessage(nullptr, GetString(IDS_IncludeInfiniteLoop), MB_OK | MB_ICONERROR);
}

void ConfigParser::LogReadingFile(const UString& iniFile)
{
	if (GetRainmeter().GetDebug()) LogDebugF(m_Skin, L"Reading file: %s", iniFile.c_str());
}

std::optional<UString> ConfigParser::ReadEnvironmentVariable(UStringView variable)
{
	const UString name(variable);
	WCHAR buffer[4096];
	SetLastError(ERROR_SUCCESS);
	const DWORD length = GetEnvironmentVariable(name.c_str(), buffer, _countof(buffer));
	if (length >= _countof(buffer) || (length == 0 && GetLastError() != ERROR_SUCCESS)) return std::nullopt;

	return UString(buffer, length);
}

UString ConfigParser::EncodeVariableUrl(UString value)
{
	StringUtil::EncodeUrl(value);
	return value;
}
