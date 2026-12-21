// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Types.h"
#include <d2d1_3.h>
#include "../String.h"
#include <wrl/client.h>

namespace Gfx {

class Canvas;

class Svg
{
public:
	Svg(const UString& source);
	~Svg();

	Svg(const Svg& other) = delete;
	Svg& operator=(Svg other) = delete;

	FLOAT GetWidth() const { return m_Size.width; }
	FLOAT GetHeight() const { return m_Size.height; }
	const UString& GetSource() const { return m_Source; }
	static bool IsInlineData(UStringView source) { return source.starts_with(L"<svg"); }

	HRESULT Load(const Canvas& canvas);
	HRESULT SetAttribute(const UString& selector, const UString& attribute, const UString& value);
	bool HasDeviceResources() const { return m_Document != nullptr; }
	void InvalidateDeviceResources() { m_Document.Reset(); }

private:
	friend class Canvas;
	friend class PlatformCanvas;

	Gfx::Size GetIntrinsicSize() const;

	UString m_Source;
	bool m_InlineData;
	Gfx::Size m_Size;
	Microsoft::WRL::ComPtr<ID2D1SvgDocument> m_Document;
};

}  // namespace Gfx
