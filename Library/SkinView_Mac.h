// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#import <AppKit/AppKit.h>

@interface SkinView : NSView <NSTextInputClient>
- (BOOL)loadSkin:(NSURL*)url;
- (BOOL)wantsKeyboardFocus;
@end
