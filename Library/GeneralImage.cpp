// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "GeneralImage.h"
#include "Logger.h"
#include "Skin.h"
#ifdef _WIN32
#include "../Common/PathUtil.h"
#include "../Common/Gfx/Util/BitmapLoader.h"
#include <commoncontrols.h>
#else
#include <filesystem>
#endif  // _WIN32
#include "../Common/StringParser.h"
#include <algorithm>
#include <cmath>

#ifdef _WIN32
namespace {

struct SystemImage
{
	int index;
	int list;
};

std::optional<SystemImage> ParseSystemImage(const UString& imageName)
{
	StringParser parser(imageName);
	if (!parser.Consume(USTR("SystemImage:"))) return std::nullopt;

	const auto index = parser.ConsumeInt();
	if (!index || *index < 0 || !parser.Consume(USTR(','))) return std::nullopt;

	const auto list = parser.ConsumeRestInt();
	if (!list || *list < SHIL_LARGE || *list > SHIL_JUMBO) return std::nullopt;

	return SystemImage{ *index, *list };
}

HRESULT LoadSystemImage(const SystemImage& systemImage, Gfx::Bitmap* bitmap, const Gfx::Canvas& canvas)
{
	// Windows returns SMALL, LARGE, and EXTRALARGE system image lists scaled to the system DPI.
	// This is based on process DPI awareness, so a DPI-unaware thread context cannot disable it.
	// Rainmeter treats an image's pixel dimensions as its logical meter size, then applies display
	// scaling later. Using that icon directly could make the icon larger if an explicit W/H has not
	// been set.
	Microsoft::WRL::ComPtr<IImageList> imageList;
	HRESULT hr = SHGetImageList(systemImage.list, IID_IImageList, (void**)imageList.GetAddressOf());
	int targetWidth = 0;
	int targetHeight = 0;
	if (SUCCEEDED(hr)) hr = imageList->GetIconSize(&targetWidth, &targetHeight);

	// Recover the requested list's logical size using the system DPI that the Shell used. JUMBO is
	// always 256 pixels and must not be normalized.
	if (SUCCEEDED(hr) && systemImage.list <= SHIL_EXTRALARGE)
	{
		const float dpiScale = (float)GetDpiForSystem() / USER_DEFAULT_SCREEN_DPI;
		targetWidth = (int)roundf(targetWidth / dpiScale);
		targetHeight = (int)roundf(targetHeight / dpiScale);
	}

	// A different DPI-scaled system image list may already be closer to the logical target. For
	// example, LARGE is 48 pixels at 150% DPI. Prefer that native icon and resample only the remaining
	// difference. On a tie, prefer the larger source so the final conversion downsamples.
	int imageWidth = targetWidth;
	int bestDistance = INT_MAX;
	for (int list = SHIL_LARGE; SUCCEEDED(hr) && list <= SHIL_JUMBO; ++list)
	{
		Microsoft::WRL::ComPtr<IImageList> candidate;
		if (FAILED(SHGetImageList(list, IID_IImageList, (void**)candidate.GetAddressOf()))) continue;

		int width = 0;
		int height = 0;
		if (FAILED(candidate->GetIconSize(&width, &height))) continue;

		const int widthDelta = width > targetWidth ? width - targetWidth : targetWidth - width;
		const int heightDelta = height > targetHeight ? height - targetHeight : targetHeight - height;
		const int distance = widthDelta + heightDelta;
		if (distance < bestDistance ||
			(distance == bestDistance && width >= targetWidth && imageWidth < targetWidth))
		{
			imageList = std::move(candidate);
			imageWidth = width;
			bestDistance = distance;
		}
	}

	HICON icon = nullptr;
	if (SUCCEEDED(hr)) hr = imageList->GetIcon(systemImage.index, ILD_TRANSPARENT, &icon);
	if (SUCCEEDED(hr))
	{
		// Convert the selected physical-sized icon to the requested logical size.
		const float scale = targetWidth > 0 ? (float)imageWidth / targetWidth : 1.0f;
		hr = Gfx::Util::BitmapLoader::LoadBitmapFromIcon(canvas, bitmap, icon, scale);
	}

	if (icon) DestroyIcon(icon);
	return hr;
}

}  // namespace
#endif  // _WIN32

// GrayScale Matrix
const Gfx::ColorMatrix GeneralImage::c_GreyScaleMatrix({
	0.299f, 0.299f, 0.299f, 0.0f,
	0.587f, 0.587f, 0.587f, 0.0f,
	0.114f, 0.114f, 0.114f, 0.0f,
	  0.0f,   0.0f,   0.0f, 1.0f,
	  0.0f,   0.0f,   0.0f, 0.0f
});

const Gfx::ColorMatrix GeneralImage::c_IdentityMatrix({
	1.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 1.0f, 0.0f, 0.0f,
	0.0f, 0.0f, 1.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 1.0f,
	0.0f, 0.0f, 0.0f, 0.0f
});

GeneralImageHelper_DefineOptionArray(GeneralImage::c_DefaultOptionArray, "");

GeneralImage::GeneralImage(const WCHAR* name, const WCHAR** optionArray, bool disableTransform, Skin* skin) :
	m_Bitmap(nullptr),
	m_BitmapProcessed(nullptr),
	m_Skin(skin),
	m_Name(name ? name : USTR("ImageName")),
	m_OptionArray(optionArray ? optionArray : c_DefaultOptionArray),
	m_DisableTransform(disableTransform),
	m_Options()
{
}

GeneralImage::~GeneralImage()
{
	DisposeImage();
}

void GeneralImage::DisposeImage()
{
	m_Bitmap.reset();
	m_BitmapProcessed.reset();
}

void GeneralImage::InvalidateDeviceResources()
{
	if (m_Bitmap && m_Bitmap->GetBitmap())
	{
		m_Bitmap->GetBitmap()->InvalidateDeviceResources();
	}

	if (m_BitmapProcessed && m_BitmapProcessed->GetBitmap())
	{
		m_BitmapProcessed->GetBitmap()->InvalidateDeviceResources();
	}
}

bool GeneralImage::IsLoaded()
{
	return GetImage() != nullptr;
}

Gfx::Bitmap* GeneralImage::GetImage()
{
	Gfx::Bitmap* bitmap = m_BitmapProcessed ? m_BitmapProcessed->GetBitmap() :
		(m_Bitmap ? m_Bitmap->GetBitmap() : nullptr);
	if (bitmap && bitmap->HasDeviceResources()) return bitmap;

	if (m_ImageName.empty() || !LoadImage(m_ImageName, m_Options.m_CreateAlphaMask))
	{
		return nullptr;
	}

	return m_BitmapProcessed ? m_BitmapProcessed->GetBitmap() :
		(m_Bitmap ? m_Bitmap->GetBitmap() : nullptr);
}

void GeneralImage::ReadOptions(ConfigParser& parser, ConfigParser::OptionReader& reader, const WCHAR* imagePath)
{
	reader.ReadString(m_Path, m_OptionArray[OptionIndexImagePath], imagePath);
#ifdef _WIN32
	PathUtil::AppendBackslashIfMissing(m_Path);
#else
	std::replace(m_Path.begin(), m_Path.end(), USTR('\\'), USTR('/'));
#endif  // _WIN32

	if (!m_DisableTransform)
	{
		m_Options.m_Crop.left = m_Options.m_Crop.top = m_Options.m_Crop.right = m_Options.m_Crop.bottom = -1;
		m_Options.m_CropMode = ImageOptions::CROPMODE_TL;

		const UString& crop = reader.ReadString(m_OptionArray[OptionIndexImageCrop], USTR(""));
		if (!crop.empty())
		{
			StringParser values(crop);

			// Reads the next value of the crop, if there is one.
			auto readValue = [&]() -> std::optional<int>
			{
				values.ConsumeWhitespace();
				if (values.IsConsumed()) return std::nullopt;

				return parser.ParseInt(values.ConsumeUntilOrRest(
					USTR(','), StringParser::SkipWhitespace | StringParser::SkipNestedParentheses), 0);
			};

			const auto x = readValue();
			const auto y = readValue();
			const auto width = readValue();
			const auto height = readValue();
			if (x && y && width && height)
			{
				m_Options.m_Crop.left   = (FLOAT)*x;
				m_Options.m_Crop.top    = (FLOAT)*y;
				m_Options.m_Crop.right  = (FLOAT)(*x + *width);
				m_Options.m_Crop.bottom = (FLOAT)(*y + *height);

				if (const auto mode = readValue())
				{
					m_Options.m_CropMode = (ImageOptions::CROPMODE)*mode;
				}
			}
			else
			{
				const UString sectionName(reader.FindSectionName());
				LogErrorF(m_Skin, USTR("%ls=%ls is not valid in [%ls]"), m_OptionArray[OptionIndexImageCrop], crop.c_str(),
					sectionName.c_str());
			}

			if (m_Options.m_CropMode < ImageOptions::CROPMODE_TL || m_Options.m_CropMode > ImageOptions::CROPMODE_C)
			{
				m_Options.m_CropMode = ImageOptions::CROPMODE_TL;
				const UString sectionName(reader.FindSectionName());
				LogErrorF(m_Skin, USTR("%ls=%ls (origin) is not valid in [%ls]"), m_OptionArray[OptionIndexImageCrop], crop.c_str(),
					sectionName.c_str());
			}
		}
	}

	m_Options.m_GreyScale = reader.ReadBool(m_OptionArray[OptionIndexGreyscale], false);

	Gfx::Color tint = reader.ReadColor(m_OptionArray[OptionIndexImageTint], Gfx::Color(Gfx::Color::White));
	int alpha = reader.ReadInt(m_OptionArray[OptionIndexImageAlpha], (INT)(tint.a * 255));  // for backwards compatibility
	alpha = std::min(255, alpha);
	alpha = std::max(0, alpha);

	m_Options.m_ColorMatrix = c_IdentityMatrix;

	// Read in the Color Matrix
	// It has to be read in like this because it crashes when reading over 17 floats
	// at one time. The parser does it fine, but after putting the returned values
	// into the Color Matrix the next time the parser is used it crashes.
	// Note: is this still relevant? Kept for BWC
	auto readMatrixRow = [&](size_t optionIndex, int row) -> bool
	{
		StringParser values(reader.ReadString(m_OptionArray[optionIndex], USTR("")));
		FLOAT parsed[5] = { 0 };
		for (auto& value : parsed)
		{
			if (values.IsConsumed()) return false;

			value = (FLOAT)parser.ParseDouble(values.ConsumeUntilOrRest(USTR(';'), StringParser::SkipWhitespace), 0.0);
		}

		if (!values.IsConsumed()) return false;

		for (int i = 0; i < 4; ++i)  // The fifth column is fixed.
		{
			m_Options.m_ColorMatrix[row][i] = parsed[i];
		}
		return true;
	};

	if (!readMatrixRow(OptionIndexColorMatrix1, 0)) m_Options.m_ColorMatrix[0][0] = tint.r;
	if (!readMatrixRow(OptionIndexColorMatrix2, 1)) m_Options.m_ColorMatrix[1][1] = tint.g;
	if (!readMatrixRow(OptionIndexColorMatrix3, 2)) m_Options.m_ColorMatrix[2][2] = tint.b;
	if (!readMatrixRow(OptionIndexColorMatrix4, 3)) m_Options.m_ColorMatrix[3][3] = alpha / 255.0f;
	readMatrixRow(OptionIndexColorMatrix5, 4);

	static constexpr ConfigParser::EnumOption<Gfx::Util::FlipType> s_Flips[] =
	{
		{ USTR("NONE"), Gfx::Util::FlipType::None },
		{ USTR("HORIZONTAL"), Gfx::Util::FlipType::Horizontal },
		{ USTR("VERTICAL"), Gfx::Util::FlipType::Vertical },
		{ USTR("BOTH"), Gfx::Util::FlipType::Both },
	};
	m_Options.m_Flip = reader.ReadEnum(m_OptionArray[OptionIndexImageFlip], Gfx::Util::FlipType::None, s_Flips);

	if (!m_DisableTransform)
	{
		m_Options.m_Rotate = (FLOAT)reader.ReadFloat(m_OptionArray[OptionIndexImageRotate], 0.0);
	}

	m_Options.m_UseExifOrientation = reader.ReadBool(m_OptionArray[OptionIndexUseExifOrientation], false);
}

bool GeneralImage::LoadImage(const UString& imageName, bool createAlphaMask)
{
	m_ImageName = imageName;

	if (!m_Skin || imageName.empty())
	{
		DisposeImage();
		return false;
	}

	const bool hasImage = m_Bitmap && m_Bitmap->GetBitmap()->HasDeviceResources() &&
		m_Options.m_CreateAlphaMask == createAlphaMask;
	auto loadImageIfNeeded = [&](const ImageOptions& info, auto&& loader)
	{
		auto handle = GetImageCache().Get(info);
		if (!handle || !handle->GetBitmap()->HasDeviceResources())
		{
			auto bitmap = std::make_unique<Gfx::Bitmap>(info.m_Path, 0, info.m_CreateAlphaMask);
			if (loader(bitmap.get()))
			{
				GetImageCache().Put(info, bitmap.release());
				handle = GetImageCache().Get(info);
			}
			else
			{
				handle.reset();
			}
		}

		DisposeImage();
		if (!handle) return false;

		m_Bitmap = std::move(handle);
		m_Options.m_Path = info.m_Path;
		m_Options.m_FileSize = info.m_FileSize;
		m_Options.m_FileTime = info.m_FileTime;
		m_Options.m_CreateAlphaMask = info.m_CreateAlphaMask;
		ApplyTransforms();
		return true;
	};

#ifdef _WIN32
	const auto systemImage = ParseSystemImage(imageName);
	if (systemImage)
	{
		ImageOptions info;
		info.m_Path = imageName;
		info.m_FileSize = 1;
		info.m_FileTime = 1;
		info.m_CreateAlphaMask = createAlphaMask;

		if (hasImage && m_Bitmap->GetKey() == info)
		{
			ApplyTransforms();
			return true;
		}

		return loadImageIfNeeded(info, [&](Gfx::Bitmap* bitmap)
		{
			return SUCCEEDED(LoadSystemImage(*systemImage, bitmap, m_Skin->GetCanvas()));
		});
	}

	UString filename = m_Path + imageName;
	m_Skin->MakePathAbsolute(filename);

	// Check extension and if it is missing, add .png
	size_t pos = filename.rfind(USTR('\\'));
	if (filename.find(USTR('.'), (pos == UString::npos) ? 0 : pos + 1) == UString::npos)
	{
		filename += USTR(".png");
	}
#else
	UString name = imageName;
	std::replace(name.begin(), name.end(), USTR('\\'), USTR('/'));
	auto path = std::filesystem::path(m_Path) / std::filesystem::path(name);
	if (!path.has_extension()) path += USTR(".png");
	UString filename = path.u16string();
	m_Skin->MakePathAbsolute(filename);
#endif  // _WIN32

	if (hasImage && !m_Bitmap->GetBitmap()->HasFileChanged(filename))
	{
		ApplyTransforms();
		return true;
	}

	ImageOptions info;
	Gfx::Bitmap::GetFileInfo(filename, &info);
	info.m_CreateAlphaMask = createAlphaMask;
	if (!info.isValid())
	{
		LogErrorF(m_Skin, USTR("%ls: Unable to open: %ls"), m_Name, filename.c_str());
		DisposeImage();
		return false;
	}

	return loadImageIfNeeded(info, [&](Gfx::Bitmap* bitmap)
	{
		return bitmap->Load(m_Skin->GetCanvas());
	});
}

Gfx::Size GeneralImage::ApplyCrop(Gfx::Util::EffectStream* stream, Gfx::Bitmap* bitmap) const
{
	const FLOAT imageW = (FLOAT)bitmap->GetWidth();
	const FLOAT imageH = (FLOAT)bitmap->GetHeight();

	auto& canvas = m_Skin->GetCanvas();

	// Make sure to get the any size changes from EXIF data
	auto size = stream->GetSize(canvas);
	if (size.width <= 0.0f && size.height <= 0.0f)
	{
		size.width = imageW;
		size.height = imageH;
	}

	const auto& crop = m_Options.m_Crop;
	if (crop.right == -1.0f && crop.left == -1.0f && crop.top == -1.0f && crop.bottom == -1.0f)
	{
		return size;
	}

	if (crop.right - crop.left >= 0.0f && crop.bottom - crop.top >= 0.0f)
	{
		FLOAT x = 0.0f;
		FLOAT y = 0.0f;

		switch (m_Options.m_CropMode)
		{
		case ImageOptions::CROPMODE_TL:
		default:
			x = crop.left;
			y = crop.top;
			break;

		case ImageOptions::CROPMODE_TR:
			x = crop.left + size.width;
			y = crop.top;
			break;

		case ImageOptions::CROPMODE_BR:
			x = crop.left + size.width;
			y = crop.top + size.height;
			break;

		case ImageOptions::CROPMODE_BL:
			x = crop.left;
			y = crop.top + size.height;
			break;

		case ImageOptions::CROPMODE_C:
			x = crop.left + (size.width / 2.0f);
			y = crop.top + (size.height / 2.0f);
			break;
		}

		const Gfx::Rect rect = Gfx::Rect(x, y, crop.right - crop.left + x, crop.bottom - crop.top + y);
		stream->Crop(canvas, rect);

		size.width = rect.right - rect.left;
		size.height = rect.bottom - rect.top;
	}

	return size;
}

void GeneralImage::ApplyTransforms()
{
	if (!m_Bitmap) return;

	auto* bitmap = m_Bitmap->GetBitmap();
	if (!HasActiveTransforms(bitmap))
	{
		m_BitmapProcessed.reset();
		return;
	}

	if (m_BitmapProcessed && m_BitmapProcessed->GetKey() == m_Options &&
		m_BitmapProcessed->GetBitmap()->HasDeviceResources()) return;

	m_BitmapProcessed.reset();

	auto handle = GetImageCache().Get(m_Options);
	if (!handle || !handle->GetBitmap()->HasDeviceResources())
	{
		auto& canvas = m_Skin->GetCanvas();
		std::unique_ptr<Gfx::Util::EffectStream> stream(bitmap->CreateEffectStream());

		// Apply EXIF orientation, crop, tint, flip and rotation in this order for compatibility.
		if (m_Options.m_UseExifOrientation) stream->ApplyExifOrientation(canvas);

		const auto crop = ApplyCrop(stream.get(), bitmap);
		auto* croppedBitmap = stream->ToBitmap(canvas, &crop);
		if (!croppedBitmap) return;

		std::unique_ptr<Gfx::Bitmap> cropped;
		if (croppedBitmap != bitmap)
		{
			cropped.reset(croppedBitmap);
			stream.reset(croppedBitmap->CreateEffectStream());
		}

		if (m_Options.m_GreyScale) stream->Tint(canvas, c_GreyScaleMatrix);
		if (m_Options.m_ColorMatrix != c_IdentityMatrix) stream->Tint(canvas, m_Options.m_ColorMatrix);
		stream->Flip(canvas, m_Options.m_Flip);
		if (m_Options.m_Rotate != 0.0f) stream->Rotate(canvas, m_Options.m_Rotate);

		auto* newBitmap = stream->ToBitmap(canvas, nullptr);
		stream.reset();
		if (!newBitmap || newBitmap == bitmap) return;

		// ToBitmap may return the cropped bitmap itself when there are no further effects.
		if (newBitmap == cropped.get()) cropped.release();
		GetImageCache().Put(m_Options, newBitmap);
		handle = GetImageCache().Get(m_Options);
	}

	if (handle)
	{
		m_BitmapProcessed = std::move(handle);
	}
}

bool GeneralImage::HasActiveTransforms(Gfx::Bitmap* bitmap) const
{
	if (m_Options.m_UseExifOrientation)
	{
		const int orientation = bitmap->GetOrientation();
		if (orientation >= 2 && orientation <= 8)
		{
			return true;
		}
	}

	const auto& crop = m_Options.m_Crop;
	if ((crop.right != -1.0f || crop.left != -1.0f || crop.top != -1.0f || crop.bottom != -1.0f) &&
		crop.right - crop.left >= 0.0f && crop.bottom - crop.top >= 0.0f)
	{
		return true;
	}

	return m_Options.m_GreyScale ||
		m_Options.m_ColorMatrix != c_IdentityMatrix ||
		m_Options.m_Flip != Gfx::Util::FlipType::None ||
		m_Options.m_Rotate != 0.0f;
}
