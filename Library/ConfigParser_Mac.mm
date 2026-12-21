// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#import <Foundation/Foundation.h>

#include "ConfigParser.h"
#include "Logger.h"
#include "../Mac/NSStringUtil.h"

UString ConfigParser::GetFolder(const UString& path)
{
	return path.substr(0, path.find_last_of(USTR('/')) + 1);
}

bool ConfigParser::IsAbsolute(const UString& path)
{
	return path.starts_with(USTR('/'));
}

void ConfigParser::ReportIncludeLoop(const UString& iniFile)
{
	LogErrorF(m_Skin, USTR("Too many nested includes in %ls"), iniFile.c_str());
}

void ConfigParser::LogReadingFile(const UString& iniFile)
{
#ifdef DEBUG
	LogDebugF(m_Skin, USTR("Reading file: %ls"), iniFile.c_str());
#endif  // DEBUG
}

std::optional<UString> ConfigParser::ReadEnvironmentVariable(UStringView variable)
{
	NSString* name = ToNSString(variable);
	if (!name || [name containsString:@"="]) return std::nullopt;

	const char* value = getenv(name.UTF8String);
	if (!value) return std::nullopt;

	NSString* text = [NSString stringWithUTF8String:value];
	if (!text) return std::nullopt;

	return ToWideString(text);
}

UString ConfigParser::EncodeVariableUrl(UString value)
{
	// Keep only the unreserved URL characters and percent-encode everything else.
	NSCharacterSet* allowed = [NSCharacterSet characterSetWithCharactersInString:@"0123456789-.ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijklmnopqrstuvwxyz~"];
	return ToWideString([ToNSString(value) stringByAddingPercentEncodingWithAllowedCharacters:allowed]);
}
