// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StringUtil.h"
#include "../Mac/NSStringUtil.h"

namespace StringUtil {

CharClass ClassifyChar(UChar ch)
{
	if (CFCharacterSetIsCharacterMember(CFCharacterSetGetPredefined(kCFCharacterSetWhitespaceAndNewline), ch)) return CharClass::Space;
	if (CFCharacterSetIsCharacterMember(CFCharacterSetGetPredefined(kCFCharacterSetAlphaNumeric), ch) || ch == USTR('_')) return CharClass::Word;
	return CharClass::Punctuation;
}

bool EqualsOrdinalIgnoreCase(UStringView left, UStringView right)
{
	if (left.size() != right.size()) return false;
	if (left.empty()) return true;

	// Use literal matching to avoid treating different Unicode compositions as equal.
	return [ToNSString(left) compare:ToNSString(right) options:NSCaseInsensitiveSearch | NSLiteralSearch] == NSOrderedSame;
}

namespace {

void CopyCase(WCHAR* str, size_t count, NSString* converted)
{
	// Some case conversions change the UTF-16 length. The caller supplies a fixed-size buffer.
	if (converted.length == count)
	{
		[converted getCharacters:(unichar*)str range:NSMakeRange(0, count)];
	}
}

}  // namespace

void ToLowerCase(WCHAR* str, size_t count)
{
	CopyCase(str, count, ToNSString(UStringView(str, count)).lowercaseString);
}

void ToUpperCase(WCHAR* str, size_t count)
{
	CopyCase(str, count, ToNSString(UStringView(str, count)).uppercaseString);
}

void ToProperCase(WCHAR* str, size_t count)
{
	CopyCase(str, count, ToNSString(UStringView(str, count)).capitalizedString);
}

}  // namespace StringUtil
