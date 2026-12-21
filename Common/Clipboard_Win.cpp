// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Clipboard.h"

namespace Clipboard {

void SetText(const UString& text)
{
	if (OpenClipboard(nullptr))
	{
		// Include terminating null char
		size_t len = text.length() + 1;

		HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, len * sizeof(WCHAR));
		if (hMem)
		{
			LPVOID data = GlobalLock(hMem);
			if (data)
			{
				memcpy(data, text.c_str(), len * sizeof(WCHAR));
				GlobalUnlock(hMem);

				EmptyClipboard();
				if (!SetClipboardData(CF_UNICODETEXT, hMem))
				{
					GlobalFree(hMem);
				}
			}
		}

		CloseClipboard();
	}
}

std::optional<UString> GetText()
{
	if (!IsClipboardFormatAvailable(CF_UNICODETEXT) || !OpenClipboard(nullptr)) return std::nullopt;

	std::optional<UString> text;
	HANDLE hMem = GetClipboardData(CF_UNICODETEXT);
	if (hMem)
	{
		const WCHAR* data = (const WCHAR*)GlobalLock(hMem);
		if (data)
		{
			// The block is not required to be null terminated within its allocated size, so the
			// length is bounded by the block itself.
			const size_t maxLen = GlobalSize(hMem) / sizeof(WCHAR);
			text.emplace(data, wcsnlen(data, maxLen));

			GlobalUnlock(hMem);
		}
	}

	CloseClipboard();
	return text;
}

}  // namespace Clipboard
