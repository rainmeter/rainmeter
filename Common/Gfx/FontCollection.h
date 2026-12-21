// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../WinTypes.h"

#ifdef _WIN32
#include "FontCollection_Win.h"
#else
#include "FontCollection_Mac.h"
#endif  // _WIN32

namespace Gfx {

UINT32 FormatFontFamilies(std::vector<UString>& names, UString& families);

// Stores fonts supplied by a skin.
class FontCollection final : private PlatformFontCollection
{
public:
	~FontCollection();

	FontCollection(const FontCollection& other) = delete;
	FontCollection& operator=(FontCollection other) = delete;

	bool AddFile(const UChar* file);

	bool InitializeCollection();

	bool GetSystemFontFamilies(UINT32& familyCount, UString& families);
	bool GetFontFamilies(UINT32& familyCount, UString& families);

protected:
	FontCollection();

private:
	friend class Canvas;
	friend class TextFormat;
};

}  // namespace Gfx
