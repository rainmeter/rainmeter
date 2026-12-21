// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#import <Foundation/Foundation.h>
#include <string>
#include "../Common/String.h"

inline NSString* ToNSString(UStringView value)
{
	return [[NSString alloc] initWithBytes:value.data() length:value.size() * sizeof(UChar) encoding:NSUTF16LittleEndianStringEncoding];
}

inline UString ToWideString(NSString* text)
{
	NSData* data = [text dataUsingEncoding:NSUTF16LittleEndianStringEncoding];
	UString result(data.length / sizeof(UChar), USTR('\0'));
	[data getBytes:result.data() length:data.length];
	return result;
}
