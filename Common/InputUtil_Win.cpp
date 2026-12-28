// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "InputUtil.h"

namespace InputUtil {

UINT GetCaretBlinkTime()
{
	const UINT interval = ::GetCaretBlinkTime();
	return interval == INFINITE ? 0 : interval;
}

FLOAT GetCaretWidth()
{
	DWORD width = 1;
	if (!SystemParametersInfo(SPI_GETCARETWIDTH, 0, &width, 0) || width == 0) return 1.0f;

	return (FLOAT)width;
}

Gfx::Color GetSelectionColor()
{
	const COLORREF highlight = GetSysColor(COLOR_HIGHLIGHT);
	return Gfx::Color(GetRValue(highlight) / 255.0f, GetGValue(highlight) / 255.0f, GetBValue(highlight) / 255.0f, 1.0f);
}

}  // namespace InputUtil
