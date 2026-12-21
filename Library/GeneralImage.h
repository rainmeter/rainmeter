// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/Gfx/Types.h"
#include "../Common/Gfx/Bitmap.h"
#include "../Common/Gfx/Util/EffectStream.h"
#include "../Common/String.h"
#include "ConfigParser.h"
#include "Skin.h"
#include "ImageCache.h"
#include "ImageOptions.h"

// Helper macro to define an array of option names. A prefix must be given.
#define GeneralImageHelper_DefineOptionArray(name, prefix) \
	const WCHAR* (name)[GeneralImage::OptionCount] = { \
		USTR(prefix) USTR("ImageCrop"), \
		USTR(prefix) USTR("Greyscale"), \
		USTR(prefix) USTR("ImageTint"), \
		USTR(prefix) USTR("ImageAlpha"), \
		USTR(prefix) USTR("ColorMatrix1"), \
		USTR(prefix) USTR("ColorMatrix2"), \
		USTR(prefix) USTR("ColorMatrix3"), \
		USTR(prefix) USTR("ColorMatrix4"), \
		USTR(prefix) USTR("ColorMatrix5"), \
		USTR(prefix) USTR("ImageFlip"), \
		USTR(prefix) USTR("ImageRotate"), \
		USTR(prefix) USTR("UseExifOrientation"), \
		USTR(prefix) USTR("ImagePath") \
	};

class GeneralImage
{
public:
	enum OptionIndex
	{
		OptionIndexImageCrop = 0,
		OptionIndexGreyscale,
		OptionIndexImageTint,
		OptionIndexImageAlpha,
		OptionIndexColorMatrix1,
		OptionIndexColorMatrix2,
		OptionIndexColorMatrix3,
		OptionIndexColorMatrix4,
		OptionIndexColorMatrix5,
		OptionIndexImageFlip,
		OptionIndexImageRotate,
		OptionIndexUseExifOrientation,
		OptionIndexImagePath,

		OptionCount
	};

	GeneralImage(const WCHAR* name = USTR("ImageName"), const WCHAR** optionArray = c_DefaultOptionArray, bool disableTransform = false, Skin* skin = nullptr);
	~GeneralImage();

	void DisposeImage();
	void InvalidateDeviceResources();

	bool IsLoaded();
	Gfx::Bitmap* GetImage();

	void ReadOptions(ConfigParser& parser, ConfigParser::OptionReader& reader, const WCHAR* imagePath = USTR(""));
	bool LoadImage(const UString& imageName, bool createAlphaMask = false);

private:
	Gfx::Size ApplyCrop(Gfx::Util::EffectStream* stream, Gfx::Bitmap* bitmap) const;
	void ApplyTransforms();
	bool HasActiveTransforms(Gfx::Bitmap* bitmap) const;

	std::unique_ptr<ImageCacheHandle> m_Bitmap;
	std::unique_ptr<ImageCacheHandle> m_BitmapProcessed;
	Skin* m_Skin;

	const WCHAR* m_Name;
	const WCHAR** m_OptionArray;
	const bool m_DisableTransform;

	ImageOptions m_Options;

	UString m_Path;
	UString m_ImageName;

	static const Gfx::ColorMatrix c_GreyScaleMatrix;
	static const Gfx::ColorMatrix c_IdentityMatrix;
	static const WCHAR* c_DefaultOptionArray[OptionCount];
};
