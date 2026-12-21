// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#import "SkinView_Mac.h"
#import <CoreGraphics/CoreGraphics.h>
#include <cstdio>

@interface SkinWindow : NSWindow
@end

@implementation SkinWindow
- (BOOL)canBecomeKeyWindow
{
	return [self.contentView isKindOfClass:SkinView.class] && [(SkinView*)self.contentView wantsKeyboardFocus];
}
@end

@interface AppDelegate : NSObject <NSApplicationDelegate>
@end

@implementation AppDelegate
{
	NSWindow* m_Window;
	SkinView* m_View;
	NSURL* m_SkinURL;
	NSStatusItem* m_StatusItem;
}

- (void)applicationDidFinishLaunching:(NSNotification*)notification
{
	m_StatusItem = [[NSStatusBar systemStatusBar] statusItemWithLength:NSSquareStatusItemLength];
	m_StatusItem.button.image = [NSImage imageWithSystemSymbolName:@"drop.fill" accessibilityDescription:@"Rainmeter"];

	NSMenu* menu = [[NSMenu alloc] init];
	NSMenuItem* refreshItem = [menu addItemWithTitle:@"Refresh" action:@selector(refresh:) keyEquivalent:@"r"];
	refreshItem.target = self;
	[menu addItem:[NSMenuItem separatorItem]];
	NSMenuItem* exitItem = [menu addItemWithTitle:@"Exit" action:@selector(terminate:) keyEquivalent:@"q"];
	exitItem.target = NSApp;
	m_StatusItem.menu = menu;

	m_Window = [[SkinWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1, 1)
		styleMask:NSWindowStyleMaskBorderless
		backing:NSBackingStoreBuffered
		defer:NO];
	m_Window.opaque = NO;
	m_Window.backgroundColor = [NSColor clearColor];
	m_Window.hasShadow = NO;
	m_Window.ignoresMouseEvents = YES;
	m_Window.level = CGWindowLevelForKey(kCGDesktopWindowLevelKey) + 1;
	m_Window.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces |
		NSWindowCollectionBehaviorStationary |
		NSWindowCollectionBehaviorIgnoresCycle;

	m_View = [[SkinView alloc] initWithFrame:m_Window.contentView.bounds];
	m_Window.contentView = m_View;

	m_SkinURL = [NSURL fileURLWithPath:[NSProcessInfo processInfo].arguments[1]];
	[self refresh:nil];
}

- (void)refresh:(id)sender
{
	if ([m_View loadSkin:m_SkinURL] && !m_Window.visible)
	{
		[m_Window center];
		[m_Window orderFrontRegardless];
	}
}

@end

int main(int argc, char* argv[])
{
	if (argc < 2 || !argv[1][0] || argv[1][0] == '-')
	{
		std::fprintf(stderr, "Usage: Rainmeter <skin.ini>\n");
		return 1;
	}

	@autoreleasepool
	{
		NSApplication* application = [NSApplication sharedApplication];
		// NSApplication holds a weak reference to its delegate.
		__attribute__((objc_precise_lifetime)) AppDelegate* delegate = [[AppDelegate alloc] init];
		application.delegate = delegate;
		[application run];
	}

	return 0;
}
