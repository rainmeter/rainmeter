// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Types.h"
#include "../String.h"
#include <d2d1_3.h>
#include <DXGI1_2.h>
#include <wrl/client.h>
#include <vector>
#include <dwrite_1.h>
#include <wincodec.h>
#include <d3d11.h>
#include <dcomp.h>
#include <bit>
#include "ankerl/unordered_dense.h"

template <>
struct ankerl::unordered_dense::hash<Gfx::Color>
{
	using is_avalanching = void;

	[[nodiscard]] auto operator()(const Gfx::Color& color) const noexcept -> uint64_t
	{
		const auto normalizeFloatBits = [](FLOAT value) -> uint32_t
		{
			// Handle positive and negative floating point zeros.
			return value == 0.0f ? 0 : std::bit_cast<uint32_t>(value);
		};

		const auto combineFloat = [&](FLOAT first, FLOAT second) -> uint64_t
		{
			return static_cast<uint64_t>(normalizeFloatBits(first)) | (static_cast<uint64_t>(normalizeFloatBits(second)) << 32);
		};

		uint64_t hash = ankerl::unordered_dense::detail::wyhash::hash(combineFloat(color.r, color.g));
		hash = ankerl::unordered_dense::detail::wyhash::mix(hash, combineFloat(color.b, color.a));
		return hash;
	}
};

namespace Gfx {

template<typename T>
using ComPtr = Microsoft::WRL::ComPtr<T>;

class Canvas;
class Svg;
class TextFormat;

namespace Util {
class BitmapLoader;
}

class PlatformCanvas
{
public:
	using DeviceLostCallback = void (*)();
	static bool Initialize(bool hardwareAccelerated, DeviceLostCallback deviceLostCallback = nullptr);
	static void Finalize();
	static bool AttachDevice();
	static HRESULT CreateCompositionDevice(IDCompositionDevice** device);

	static HRESULT InitializeDeviceContextForWindow(Canvas& canvas, HWND window);
	static HDC GetDC(Canvas& canvas);
	static void ReleaseDC(Canvas& canvas);

	static bool DrawSvg(Canvas& canvas, Svg* svg, const Gfx::Rect& dstRect, const Gfx::Rect* clipRect = nullptr);

private:
	friend class Canvas;

	PlatformCanvas() = default;
	~PlatformCanvas() = default;

protected:
	static ComPtr<ID2D1DeviceContext5> CreateDeviceContext();

	// Computes the origin DrawTextW() passes to DrawTextLayout(). This is not |rect|'s top-left:
	// it carries the GDI+ compatibility offsets, so anything positioned against the rendered
	// glyphs (e.g. a caret) must go through here rather than recomputing them.
	static Gfx::Point GetTextDrawPosition(const Canvas& canvas, TextFormat& format, const Gfx::Rect& rect);

	// Creates (or reuses) the text layout for |srcStr| exactly as DrawTextW() would, and reports
	// the draw origin along with the length of the string the layout was built over.
	static bool PrepareTextLayout(Canvas& canvas, const UString& srcStr, TextFormat& format, const Gfx::Rect& rect, Gfx::Point& drawPosition, UINT32& strLen);

	Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> GetCachedSolidColorBrush(const Gfx::Color& color);

	static bool c_HardwareAccelerated;
	static DeviceLostCallback c_DeviceLostCallback;

	// Device-dependent.
	static Microsoft::WRL::ComPtr<ID3D11Device> c_D3DDevice;
	static Microsoft::WRL::ComPtr<ID3D11DeviceContext> c_D3DContext;
	static Microsoft::WRL::ComPtr<ID2D1Device> c_D2DDevice;
	static Microsoft::WRL::ComPtr<IDXGIDevice1> c_DxgiDevice;

	// Device-independent.
	static Microsoft::WRL::ComPtr<ID2D1Factory1> c_D2DFactory;
	static Microsoft::WRL::ComPtr<IDWriteFactory1> c_DWFactory;
	static Microsoft::WRL::ComPtr<IWICImagingFactory> c_WICFactory;

	// Always kept at the default DPI for use in temporary contexts.
	static Microsoft::WRL::ComPtr<ID2D1DeviceContext5> c_EffectTarget;

	float GetDpiScale() const { return m_Dpi / 96.0f; }

	Microsoft::WRL::ComPtr<ID2D1DeviceContext5> m_Target;
	Microsoft::WRL::ComPtr<IDXGISwapChain1> m_SwapChain;
	Microsoft::WRL::ComPtr<IDXGISurface1> m_BackBuffer;
	Microsoft::WRL::ComPtr<ID2D1Bitmap1> m_TargetBitmap;

	FLOAT m_Dpi = 96.0f;
	UINT32 m_MaxBitmapSize = 0;

	bool m_ValidDeviceContext = false;
	bool m_EnableDrawAfterGdi = false;

	// |true| if PushAxisAlignedClip()/PopAxisAlignedClip() can be used.
	bool m_CanUseAxisAlignClip = true;

	ankerl::unordered_dense::map<Gfx::Color, Microsoft::WRL::ComPtr<ID2D1SolidColorBrush>> m_SolidColorBrushCache;
};

}  // namespace Gfx
