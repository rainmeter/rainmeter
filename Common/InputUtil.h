// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "String.h"
#include "Gfx/Types.h"

namespace InputUtil {

// Values match the Windows virtual keys.
enum class Key : UINT
{
	Backspace = 0x08,
	Return = 0x0D,
	Escape = 0x1B,
	End = 0x23,
	Home = 0x24,
	Left = 0x25,
	Up = 0x26,
	Right = 0x27,
	Down = 0x28,
	Insert = 0x2D,
	Delete = 0x2E,
	A = 'A',
	C = 'C',
	V = 'V',
	X = 'X',
	Y = 'Y',
	Z = 'Z'
};

// A zero blink interval means the caret stays visible.
UINT GetCaretBlinkTime();
FLOAT GetCaretWidth();
Gfx::Color GetSelectionColor();

}  // namespace InputUtil
