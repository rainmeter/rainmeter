// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#import "SkinView_Mac.h"
#include "../Common/Gfx/Canvas.h"
#include "Skin.h"
#include "MeterTextEdit.h"
#include "../Mac/NSStringUtil.h"
#include "Logger.h"
#include <cmath>
#include <memory>

namespace {

std::unique_ptr<Skin> ReadSkin(NSURL* url)
{
	auto skin = Skin::Load(ToWideString(url.path));
	if (skin->GetMeters().empty())
	{
		LogWarningF(skin.get(), USTR("No supported meters"));
		return nullptr;
	}

	return skin;
}

}  // namespace

@implementation SkinView
{
	std::unique_ptr<Skin> m_Skin;
	NSTimer* m_Timer;
	NSTimer* m_TransitionTimer;
	NSTimer* m_CaretTimer;
	BOOL m_TextMouseDown;
	BOOL m_TextDragging;
	NSString* m_MarkedText;
	NSRange m_MarkedSelection;
	MeterTextEdit* m_MarkedMeter;
	NSTrackingArea* m_MouseTrackingArea;
	NSURL* m_SkinURL;
}

- (BOOL)isFlipped
{
	return YES;
}

- (BOOL)loadSkin:(NSURL*)url
{
	auto skin = ReadSkin(url);
	if (!skin) return NO;

	[m_Timer invalidate];
	[m_TransitionTimer invalidate];
	[m_CaretTimer invalidate];
	m_CaretTimer = nil;
	m_TransitionTimer = nil;
	m_TextMouseDown = m_TextDragging = NO;
	m_MarkedText = nil;
	m_MarkedMeter = nullptr;
	m_Skin = std::move(skin);
	m_SkinURL = url;
	self.window.ignoresMouseEvents = !m_Skin->HasMouseActions();
	self.window.acceptsMouseMovedEvents = YES;

	[self updateMeters];

	const int interval = m_Skin->GetUpdateInterval();
	if (interval > 0)
	{
		__weak SkinView* view = self;
		m_Timer = [NSTimer timerWithTimeInterval:interval / 1000.0 repeats:YES block:^(NSTimer*)
		{
			[view updateMeters];
		}];
		[[NSRunLoop mainRunLoop] addTimer:m_Timer forMode:NSRunLoopCommonModes];
	}

	return YES;
}

- (void)dealloc
{
	[m_Timer invalidate];
	[m_TransitionTimer invalidate];
	[m_CaretTimer invalidate];
	[NSNotificationCenter.defaultCenter removeObserver:self];
}

- (void)updateMeters
{
	m_Skin->Update();
	[self finishInputAction];
}

- (void)finishInputAction
{
	if (m_Skin->TakeRefreshRequest())
	{
		[self loadSkin:m_SkinURL];
		return;
	}

	[self redrawSkin];
}

- (void)updateInputFocus
{
	auto* meter = m_Skin->GetInputFocusMeter();
	if (m_MarkedMeter && m_MarkedMeter != meter)
	{
		m_MarkedText = nil;
		m_MarkedMeter = nullptr;
		[self.inputContext discardMarkedText];
	}

	if (!meter)
	{
		[m_CaretTimer invalidate];
		m_CaretTimer = nil;
		m_TextDragging = NO;
		return;
	}

	if (!self.window.isKeyWindow)
	{
		[NSApp activateIgnoringOtherApps:YES];
		[self.window makeKeyWindow];
	}

	if (self.window.firstResponder != self) [self.window makeFirstResponder:self];
	if (!m_CaretTimer)
	{
		__weak SkinView* view = self;
		m_CaretTimer = [NSTimer timerWithTimeInterval:0.1 repeats:YES block:^(NSTimer*)
		{
			[view updateCaret];
		}];
		[[NSRunLoop mainRunLoop] addTimer:m_CaretTimer forMode:NSRunLoopCommonModes];
	}
}

- (void)updateCaret
{
	auto* meter = m_Skin->GetInputFocusMeter();
	if (meter && meter->NeedsCaretRedraw()) self.needsDisplay = YES;
}

- (void)redrawSkin
{
	[self updateInputFocus];
	self.window.ignoresMouseEvents = !m_Skin->HasMouseActions();
	const auto bounds = m_Skin->GetSize();
	const NSSize size = NSMakeSize(bounds.width, bounds.height);

	if (!NSEqualSizes(size, self.bounds.size))
	{
		// Keep the top left corner fixed as the text changes width.
		NSRect frame = self.window.frame;
		frame.origin.y += frame.size.height - size.height;
		frame.size = size;
		[self.window setFrame:frame display:NO];
	}

	self.needsDisplay = YES;
	if (m_Skin->HasActiveTransition() && !m_TransitionTimer)
	{
		__weak SkinView* view = self;
		m_TransitionTimer = [NSTimer timerWithTimeInterval:m_Skin->GetTransitionUpdate() / 1000.0 repeats:YES block:^(NSTimer*)
		{
			[view updateTransition];
		}];
		[[NSRunLoop mainRunLoop] addTimer:m_TransitionTimer forMode:NSRunLoopCommonModes];
	}
}

- (void)updateTransition
{
	self.needsDisplay = YES;
	if (!m_Skin->HasActiveTransition())
	{
		[m_TransitionTimer invalidate];
		m_TransitionTimer = nil;
	}
}

- (BOOL)acceptsFirstMouse:(NSEvent*)event
{
	return YES;
}

- (void)updateTrackingAreas
{
	[super updateTrackingAreas];
	if (m_MouseTrackingArea) [self removeTrackingArea:m_MouseTrackingArea];

	m_MouseTrackingArea = [[NSTrackingArea alloc] initWithRect:NSZeroRect
		options:NSTrackingMouseEnteredAndExited | NSTrackingMouseMoved | NSTrackingActiveAlways | NSTrackingInVisibleRect
		owner:self userInfo:nil];
	[self addTrackingArea:m_MouseTrackingArea];
}

- (void)finishMouseActionAt:(NSPoint)point
{
	if (m_Skin->TakeRefreshRequest())
	{
		[self loadSkin:m_SkinURL];
		return;
	}

	[self redrawSkin];

	switch (m_Skin->GetMouseCursor((int)point.x, (int)point.y))
	{
	case MOUSECURSOR_HAND: [NSCursor.pointingHandCursor set]; break;
	case MOUSECURSOR_TEXT: [NSCursor.IBeamCursor set]; break;
	case MOUSECURSOR_CROSS: [NSCursor.crosshairCursor set]; break;
	case MOUSECURSOR_NO: [NSCursor.operationNotAllowedCursor set]; break;
	case MOUSECURSOR_SIZE_ALL: [NSCursor.openHandCursor set]; break;
	case MOUSECURSOR_SIZE_NS: [NSCursor.resizeUpDownCursor set]; break;
	case MOUSECURSOR_SIZE_WE: [NSCursor.resizeLeftRightCursor set]; break;
	default: [NSCursor.arrowCursor set]; break;
	}
}

- (void)trackMouse:(NSEvent*)event inside:(BOOL)inside
{
	if (!m_Skin) return;
	const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
	m_Skin->UpdateMousePosition((int)std::floor(point.x), (int)std::floor(point.y), inside);
	[self finishMouseActionAt:point];
	if (!inside) [NSCursor.arrowCursor set];
}

- (void)mouseEntered:(NSEvent*)event { [self trackMouse:event inside:YES]; }
- (void)mouseMoved:(NSEvent*)event { [self trackMouse:event inside:YES]; }
- (void)mouseExited:(NSEvent*)event { [self trackMouse:event inside:NO]; }
- (void)mouseDragged:(NSEvent*)event
{
	if (m_TextMouseDown)
	{
		if (m_TextDragging)
		{
			const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
			m_Skin->ExtendTextSelection((int)std::floor(point.x), (int)std::floor(point.y));
			[self finishInputAction];
		}

		return;
	}

	[self trackMouse:event inside:YES];
}
- (void)rightMouseDragged:(NSEvent*)event { [self trackMouse:event inside:YES]; }
- (void)otherMouseDragged:(NSEvent*)event { [self trackMouse:event inside:YES]; }

- (void)handleMouseButton:(NSEvent*)event down:(BOOL)down
{
	if (!m_Skin) return;

	const MOUSEACTION actions[][3] =
	{
		{ MOUSE_LMB_UP, MOUSE_LMB_DOWN, MOUSE_LMB_DBLCLK },
		{ MOUSE_RMB_UP, MOUSE_RMB_DOWN, MOUSE_RMB_DBLCLK },
		{ MOUSE_MMB_UP, MOUSE_MMB_DOWN, MOUSE_MMB_DBLCLK },
		{ MOUSE_X1MB_UP, MOUSE_X1MB_DOWN, MOUSE_X1MB_DBLCLK },
		{ MOUSE_X2MB_UP, MOUSE_X2MB_DOWN, MOUSE_X2MB_DBLCLK }
	};
	const NSInteger button = event.buttonNumber;
	if (button < 0 || button >= (NSInteger)std::size(actions)) return;
	const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
	const int x = (int)std::floor(point.x);
	const int y = (int)std::floor(point.y);
	m_Skin->UpdateMousePosition(x, y, NSPointInRect(point, self.bounds));
	if (button == 0 && down)
	{
		[self cancelMarkedText];
		m_TextMouseDown = m_Skin->BeginTextSelection(x, y, (event.modifierFlags & NSEventModifierFlagShift) != 0, (int)event.clickCount);
		m_TextDragging = m_TextMouseDown && event.clickCount == 1;
		if (m_TextMouseDown)
		{
			[self finishMouseActionAt:point];
			return;
		}
	}
	else if (button == 0 && m_TextMouseDown)
	{
		m_TextMouseDown = m_TextDragging = NO;
		return;
	}

	if (!down || event.clickCount % 2 != 0 || !m_Skin->DoMouseAction(x, y, actions[button][2]))
	{
		m_Skin->DoMouseAction(x, y, actions[button][down ? 1 : 0]);
	}

	[self finishMouseActionAt:point];
}

- (void)mouseDown:(NSEvent*)event { [self handleMouseButton:event down:YES]; }
- (void)mouseUp:(NSEvent*)event { [self handleMouseButton:event down:NO]; }
- (void)rightMouseDown:(NSEvent*)event { [self handleMouseButton:event down:YES]; }
- (void)rightMouseUp:(NSEvent*)event { [self handleMouseButton:event down:NO]; }
- (void)otherMouseDown:(NSEvent*)event { [self handleMouseButton:event down:YES]; }
- (void)otherMouseUp:(NSEvent*)event { [self handleMouseButton:event down:NO]; }

- (void)scrollWheel:(NSEvent*)event
{
	if (!m_Skin || event.momentumPhase != NSEventPhaseNone) return;
	const NSPoint point = [self convertPoint:event.locationInWindow fromView:nil];
	const int x = (int)std::floor(point.x);
	const int y = (int)std::floor(point.y);
	const CGFloat dx = event.scrollingDeltaX;
	const CGFloat dy = event.scrollingDeltaY;
	if (dy != 0) m_Skin->DoMouseAction(x, y, dy > 0 ? MOUSE_MW_UP : MOUSE_MW_DOWN);
	if (dx != 0) m_Skin->DoMouseAction(x, y, dx > 0 ? MOUSE_MW_LEFT : MOUSE_MW_RIGHT);
	[self finishMouseActionAt:point];
}

- (BOOL)wantsKeyboardFocus
{
	return m_Skin && m_Skin->GetInputFocusMeter();
}

- (BOOL)acceptsFirstResponder
{
	return [self wantsKeyboardFocus];
}

- (void)viewDidMoveToWindow
{
	[super viewDidMoveToWindow];
	[NSNotificationCenter.defaultCenter removeObserver:self name:NSWindowDidResignKeyNotification object:nil];
	if (self.window)
	{
		[NSNotificationCenter.defaultCenter addObserver:self selector:@selector(windowDidResignKey:)
			name:NSWindowDidResignKeyNotification object:self.window];
	}
}

- (void)windowDidResignKey:(NSNotification*)notification
{
	if (!m_Skin || !m_Skin->GetInputFocusMeter()) return;

	[self cancelMarkedText];
	m_Skin->DismissInputFocus();
	[self finishInputAction];
}

- (void)keyDown:(NSEvent*)event
{
	if (!m_Skin || !m_Skin->GetInputFocusMeter())
	{
		[super keyDown:event];
		return;
	}

	if ([self hasMarkedText] && [self.inputContext handleEvent:event]) return;

	const auto modifiers = event.modifierFlags;
	const bool shift = (modifiers & NSEventModifierFlagShift) != 0;
	const bool command = (modifiers & NSEventModifierFlagCommand) != 0;
	const bool control = (modifiers & NSEventModifierFlagControl) != 0;
	const bool option = (modifiers & NSEventModifierFlagOption) != 0;
	NSString* characters = event.charactersIgnoringModifiers;
	if (characters.length == 1)
	{
		UINT character = [characters characterAtIndex:0];
		InputUtil::Key key;
		bool ctrl = control || option;
		switch (character)
		{
		case NSLeftArrowFunctionKey:
			key = command ? InputUtil::Key::Home : InputUtil::Key::Left;
			ctrl = !command && ctrl;
			break;

		case NSRightArrowFunctionKey:
			key = command ? InputUtil::Key::End : InputUtil::Key::Right;
			ctrl = !command && ctrl;
			break;

		case NSUpArrowFunctionKey:
			key = command ? InputUtil::Key::Home : InputUtil::Key::Up;
			ctrl = command;
			break;

		case NSDownArrowFunctionKey:
			key = command ? InputUtil::Key::End : InputUtil::Key::Down;
			ctrl = command;
			break;

		case NSHomeFunctionKey: key = InputUtil::Key::Home; ctrl = command || control; break;
		case NSEndFunctionKey: key = InputUtil::Key::End; ctrl = command || control; break;
		case NSDeleteFunctionKey: key = InputUtil::Key::Delete; break;
		case NSBackspaceCharacter:
		case NSDeleteCharacter: key = InputUtil::Key::Backspace; break;
		case NSCarriageReturnCharacter:
		case NSEnterCharacter:
		case NSNewlineCharacter: key = InputUtil::Key::Return; break;
		case 0x1B: key = InputUtil::Key::Escape; break;
		default:
			if (command || control)
			{
				if (character >= 'a' && character <= 'z') character -= 'a' - 'A';
				m_Skin->HandleTextKey((InputUtil::Key)character, true, shift);
				[self finishInputAction];
				return;
			}

			[self interpretKeyEvents:@[event]];
			return;
		}

		m_Skin->HandleTextKey(key, ctrl, shift);
		[self finishInputAction];
		return;
	}

	[self interpretKeyEvents:@[event]];
}

- (void)cancelMarkedText
{
	if (!m_MarkedMeter) return;

	m_MarkedMeter->ClearMarkedText();
	m_MarkedMeter = nullptr;
	m_MarkedText = nil;
	[self.inputContext discardMarkedText];
	self.needsDisplay = YES;
}

- (void)insertText:(id)value replacementRange:(NSRange)replacementRange
{
	auto* meter = m_Skin ? m_Skin->GetInputFocusMeter() : nullptr;
	if (!meter) return;

	if (m_MarkedMeter == meter)
	{
		meter->ClearMarkedText();
		m_MarkedText = nil;
		m_MarkedMeter = nullptr;
	}
	else if (replacementRange.location != NSNotFound)
	{
		meter->SelectRange((int)replacementRange.location, (int)replacementRange.length);
	}

	NSString* text = [value isKindOfClass:NSAttributedString.class] ? [value string] : value;
	m_Skin->HandleTextInput(ToWideString(text));
	[self finishInputAction];
}

- (void)insertText:(id)value
{
	[self insertText:value replacementRange:NSMakeRange(NSNotFound, 0)];
}

- (void)setMarkedText:(id)value selectedRange:(NSRange)selectedRange replacementRange:(NSRange)replacementRange
{
	auto* meter = m_Skin ? m_Skin->GetInputFocusMeter() : nullptr;
	if (!meter || !meter->AcceptsTextInput()) return;

	if (m_MarkedMeter != meter && replacementRange.location != NSNotFound)
	{
		meter->SelectRange((int)replacementRange.location, (int)replacementRange.length);
	}

	m_MarkedText = [value isKindOfClass:NSAttributedString.class] ? [value string] : value;
	m_MarkedMeter = meter;
	m_MarkedSelection.location = MIN(selectedRange.location, m_MarkedText.length);
	m_MarkedSelection.length = MIN(selectedRange.length, m_MarkedText.length - m_MarkedSelection.location);
	meter->SetMarkedText(ToWideString(m_MarkedText), (UINT32)NSMaxRange(m_MarkedSelection));
	self.needsDisplay = YES;
}

- (void)unmarkText
{
	if ([self hasMarkedText])
	{
		[self insertText:m_MarkedText replacementRange:NSMakeRange(NSNotFound, 0)];
	}
	else
	{
		[self cancelMarkedText];
	}
}

- (BOOL)hasMarkedText
{
	return m_MarkedText.length > 0 && m_Skin && m_MarkedMeter == m_Skin->GetInputFocusMeter();
}

- (NSRange)markedRange
{
	return [self hasMarkedText] ? NSMakeRange(m_MarkedMeter->GetSelectionStart(), m_MarkedText.length) : NSMakeRange(NSNotFound, 0);
}

- (NSRange)selectedRange
{
	auto* meter = m_Skin ? m_Skin->GetInputFocusMeter() : nullptr;
	if (!meter) return NSMakeRange(NSNotFound, 0);

	const NSUInteger start = meter->GetSelectionStart();
	if ([self hasMarkedText]) return NSMakeRange(start + m_MarkedSelection.location, m_MarkedSelection.length);
	return NSMakeRange(start, meter->GetSelectionEnd() - start);
}

- (NSArray<NSAttributedStringKey>*)validAttributesForMarkedText
{
	return @[];
}

- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)range actualRange:(NSRangePointer)actualRange
{
	auto* meter = m_Skin ? m_Skin->GetInputFocusMeter() : nullptr;
	if (!meter) return nil;

	NSString* text = ToNSString(meter->GetInputDisplayText());
	if (range.location > text.length) return nil;

	range.length = MIN(range.length, text.length - range.location);
	if (actualRange) *actualRange = range;
	return [[NSAttributedString alloc] initWithString:[text substringWithRange:range]];
}

- (NSRect)firstRectForCharacterRange:(NSRange)range actualRange:(NSRangePointer)actualRange
{
	auto* meter = m_Skin ? m_Skin->GetInputFocusMeter() : nullptr;
	Gfx::Rect caret;
	if (!meter || !meter->GetInputCaretRect(caret)) return NSZeroRect;

	if (actualRange) *actualRange = [self selectedRange];
	const NSRect rect = NSMakeRect(caret.left, caret.top, caret.right - caret.left, caret.bottom - caret.top);
	return [self.window convertRectToScreen:[self convertRect:rect toView:nil]];
}

- (NSUInteger)characterIndexForPoint:(NSPoint)point
{
	auto* meter = m_Skin ? m_Skin->GetInputFocusMeter() : nullptr;
	if (!meter) return NSNotFound;

	const NSPoint local = [self convertPoint:[self.window convertPointFromScreen:point] fromView:nil];
	return meter->GetInputIndexAtPoint(Gfx::Point((FLOAT)local.x, (FLOAT)local.y));
}

- (void)doCommandBySelector:(SEL)selector
{
	// The input context uses this when a key was not consumed by the input method.
	if (selector == @selector(cancelOperation:)) [self cancelMarkedText];
}

- (void)viewDidChangeBackingProperties
{
	[super viewDidChangeBackingProperties];
	self.needsDisplay = YES;
}

- (void)drawRect:(NSRect)dirtyRect
{
	NSRectFillUsingOperation(dirtyRect, NSCompositingOperationClear);
	if (!m_Skin) return;

	const CGFloat scale = self.window.backingScaleFactor;
	const NSSize size = self.bounds.size;
	m_Skin->SetDpiScale((float)scale);
	auto& canvas = m_Skin->GetCanvas();
	if (!canvas.Resize((int)std::ceil(size.width * scale), (int)std::ceil(size.height * scale)) || !canvas.BeginDraw()) return;

	canvas.Clear();
	m_Skin->Draw();

	if (!canvas.EndDraw()) return;
	CGImageRef image = Gfx::PlatformCanvas::CreateImage(canvas);
	if (!image) return;

	CGContextRef context = [NSGraphicsContext currentContext].CGContext;
	CGContextSaveGState(context);
	CGContextTranslateCTM(context, 0, size.height);
	CGContextScaleCTM(context, 1, -1);
	CGContextDrawImage(context, CGRectMake(0, 0, size.width, size.height), image);
	CGContextRestoreGState(context);
	CGImageRelease(image);
}

@end

void OpenMouseActionTarget(const UString& target, const UString& skinPath)
{
	NSString* text = ToNSString(target);
	NSURL* url = [NSURL URLWithString:text];
	if (!url.scheme)
	{
		NSString* path = [text stringByExpandingTildeInPath];
		if (![path isAbsolutePath]) path = [[ToNSString(skinPath) stringByDeletingLastPathComponent] stringByAppendingPathComponent:path];
		url = [NSURL fileURLWithPath:path];
	}

	[[NSWorkspace sharedWorkspace] openURL:url];
}
