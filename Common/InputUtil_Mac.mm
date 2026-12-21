// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "InputUtil.h"
#import <AppKit/AppKit.h>

namespace InputUtil {

UINT GetCaretBlinkTime()
{
	return 500;
}

FLOAT GetCaretWidth()
{
	return 1.0f;
}

Gfx::Color GetSelectionColor()
{
	NSColor* color = [NSColor.selectedTextBackgroundColor colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
	return Gfx::Color((FLOAT)color.redComponent, (FLOAT)color.greenComponent, (FLOAT)color.blueComponent, 1.0f);
}

}  // namespace InputUtil
