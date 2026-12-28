// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../String.h"
#include "Bitmap_Win.h"
#include "Canvas.h"

namespace Gfx {

class Canvas;

struct FileInfo
{
	FileInfo() : m_Path(), m_FileSize(), m_FileTime()
	{}

	UString m_Path;
	DWORD m_FileSize;
	ULONGLONG m_FileTime;

	bool isValid() { return !m_Path.empty() && m_FileSize != 0 && m_FileTime != 0; }
};

class Bitmap : private PlatformBitmap
{
public:
	Bitmap(const UString& path, int exifOrientation = 0, bool createAlphaMask = false);
	~Bitmap();

	using PlatformBitmap::GetWidth;
	using PlatformBitmap::GetHeight;
	using PlatformBitmap::AddSegment;
	using PlatformBitmap::SetSize;
	using PlatformBitmap::HasDeviceResources;
	using PlatformBitmap::InvalidateDeviceResources;

	int GetOrientation() { return m_ExifOrientation; }
	void SetOrientation(const int orientation) { m_ExifOrientation = orientation; }

	DWORD GetFileSize() { return m_FileSize; }
	void SetFileSize(const DWORD& fileSize) { m_FileSize = fileSize; }

	ULONGLONG GetFileTime() { return m_FileTime; }
	void SetFileTime(const ULONGLONG& fileTime) { m_FileTime= fileTime; }

	bool HasFileChanged(const UString& file);

	UString& GetPath() { return m_Path; }

	HRESULT Load(const Canvas& canvas);
	HRESULT LoadFromIcon(const Canvas& canvas, HICON icon, float scale = 1.0f);

	Util::EffectStream* CreateEffectStream();
	bool GetPixel(Canvas& canvas, int px, int py, Gfx::Color& color);
	bool IsPixelOpaque(int px, int py) const;

	static HRESULT GetFileInfo(const UString& path, FileInfo* fileInfo);

private:
	friend class Canvas;
	friend class Util::BitmapLoader;
	friend class Util::EffectStream;
	friend class Gfx::RenderTexture;

	Bitmap();
	Bitmap(const Bitmap& other) = delete;
	Bitmap& operator=(Bitmap other) = delete;
	bool GetCreateAlphaMask() const { return m_CreateAlphaMask; }
	void SetAlphaMask(std::vector<BYTE>& alphaMask) { m_AlphaMask.swap(alphaMask); }
	bool BuildAlphaMask(Canvas& canvas);

	int m_ExifOrientation;

	UString m_Path;
	DWORD m_FileSize;
	ULONGLONG m_FileTime;

	std::vector<BYTE> m_AlphaMask;
	bool m_CreateAlphaMask;
};

}  // namespace Gfx
