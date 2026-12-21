// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "Clipboard.h"
#include "../Mac/NSStringUtil.h"
#import <AppKit/AppKit.h>

namespace Clipboard {

void SetText(const UString& text)
{
	NSPasteboard* pasteboard = NSPasteboard.generalPasteboard;
	[pasteboard clearContents];
	[pasteboard setString:ToNSString(text) forType:NSPasteboardTypeString];
}

std::optional<UString> GetText()
{
	NSString* text = [NSPasteboard.generalPasteboard stringForType:NSPasteboardTypeString];
	return text ? std::optional<UString>(ToWideString(text)) : std::nullopt;
}

}  // namespace Clipboard
