// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../String.h"
#include "Types.h"
#include "Canvas.h"
#include <vector>

#ifdef _WIN32
#include "Bitmap_Win.h"
#else
#include "Bitmap_Mac.h"
#endif  // _WIN32

namespace Gfx {

class Canvas;

struct FileInfo
{
	UString m_Path;
	uint64_t m_FileSize = 0;
	ULONGLONG m_FileTime = 0;

	bool isValid() const;
};

class Bitmap : private PlatformBitmap
{
public:
	Bitmap(const UString& path, int exifOrientation = 0, bool createAlphaMask = false);
	~Bitmap();

	Bitmap(const Bitmap&) = delete;
	Bitmap& operator=(const Bitmap&) = delete;

	using PlatformBitmap::GetWidth;
	using PlatformBitmap::GetHeight;
	using PlatformBitmap::HasDeviceResources;

	int GetOrientation() const { return m_ExifOrientation; }
	void SetOrientation(int orientation) { m_ExifOrientation = orientation; }

	uint64_t GetFileSize() const { return m_FileInfo.m_FileSize; }
	ULONGLONG GetFileTime() const { return m_FileInfo.m_FileTime; }
	UString& GetPath() { return m_FileInfo.m_Path; }

	bool HasFileChanged(const UString& file);
	bool Load(const Canvas& canvas);
	Util::EffectStream* CreateEffectStream();
	bool GetPixel(Canvas& canvas, int px, int py, Gfx::Color& color);
	bool IsPixelOpaque(int px, int py) const;

	void InvalidateDeviceResources();

	static bool GetFileInfo(const UString& path, FileInfo* fileInfo);

private:
	friend class Canvas;
	friend struct PlatformBitmap;
	friend class Util::BitmapLoader;
	friend class RenderTexture;
	friend class Util::EffectStream;

	void SetFileSize(DWORD fileSize) { m_FileInfo.m_FileSize = fileSize; }
	void SetFileTime(ULONGLONG fileTime) { m_FileInfo.m_FileTime = fileTime; }

	bool GetCreateAlphaMask() const { return m_CreateAlphaMask; }
	void SetAlphaMask(std::vector<BYTE>& alphaMask) { m_AlphaMask.swap(alphaMask); }

	FileInfo m_FileInfo;
	int m_ExifOrientation;
	bool m_CreateAlphaMask;
	std::vector<BYTE> m_AlphaMask;
};

}  // namespace Gfx
