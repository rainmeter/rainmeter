// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "FontCollection_Win.h"

namespace Gfx {

// Wraps the DirectWrite IDWriteFontCollection for use with Canvas.
class FontCollection final : private PlatformFontCollection
{
public:
	~FontCollection();

	FontCollection(const FontCollection& other) = delete;
	FontCollection& operator=(FontCollection other) = delete;

	bool AddFile(const WCHAR* file);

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
