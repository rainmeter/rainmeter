// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../String.h"
#include <dwrite_1.h>
#include <wrl/client.h>
#include <vector>

namespace Gfx {

struct PlatformFontCollection
{
	void Dispose();
	bool GetFontFamiliesFromCollection(IDWriteFontCollection* collection, UINT32& familyCount, UString& families, bool isSystemCollection);

	std::vector<IDWriteFontFile*> m_FileReferences;
	IDWriteFontCollection* m_Collection = nullptr;
	static Microsoft::WRL::ComPtr<IDWriteFontCollection> c_SystemCollection;
};

}  // namespace Gfx
