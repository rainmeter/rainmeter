// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "Bitmap.h"

#include <ImageIO/ImageIO.h>
#include <filesystem>
#include <limits>

namespace Gfx {

namespace {

CGContextRef CreateContext(void* data, size_t width, size_t height)
{
	CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
	CGContextRef context = CGBitmapContextCreate(
		data, width, height, 8, width * 4, space,
		(CGBitmapInfo)kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
	CGColorSpaceRelease(space);
	return context;
}

}  // namespace

void Bitmap::InvalidateDeviceResources()
{
	if (m_Image) CGImageRelease(m_Image);
	m_Image = nullptr;
	m_AlphaMask.clear();
}

bool Bitmap::GetFileInfo(const UString& path, FileInfo* fileInfo)
{
	if (!fileInfo || path.empty()) return false;

	std::error_code error;
	const std::filesystem::path file(path);
	const auto size = std::filesystem::file_size(file, error);
	if (error || !size) return false;

	const auto time = std::filesystem::last_write_time(file, error);
	if (error) return false;

	*fileInfo = { path, size, (uint64_t)time.time_since_epoch().count() };
	return true;
}

bool PlatformBitmap::SetImage(Bitmap& bitmap, CGImageRef image)
{
	if (!image) return false;

	const size_t width = CGImageGetWidth(image);
	const size_t height = CGImageGetHeight(image);
	if (!width || !height || width > UINT32_MAX || height > UINT32_MAX || width > std::numeric_limits<size_t>::max() / 4 / height) return false;

	std::vector<uint8_t> alpha;
	if (bitmap.m_CreateAlphaMask)
	{
		CGContextRef context = CreateContext(nullptr, width, height);
		if (!context) return false;

		// Draw into a known RGBA pixel format before extracting the alpha channel.
		CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
		const auto* pixels = (const uint8_t*)CGBitmapContextGetData(context);
		alpha.resize(width * height);
		for (size_t i = 0; i < alpha.size(); ++i)
		{
			alpha[i] = pixels[i * 4 + 3];
		}

		CGContextRelease(context);
	}

	// Keep the image alive if it is already owned by this bitmap.
	CGImageRetain(image);
	bitmap.InvalidateDeviceResources();
	bitmap.m_Image = image;
	bitmap.m_AlphaMask = std::move(alpha);
	return true;
}

bool Bitmap::Load(const Canvas&)
{
	FileInfo info;
	if (!GetFileInfo(m_FileInfo.m_Path, &info)) return false;

	CFStringRef path = CFStringCreateWithCharacters(kCFAllocatorDefault, (const UniChar*)info.m_Path.data(), info.m_Path.size());
	if (!path) return false;

	CFURLRef url = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, path, kCFURLPOSIXPathStyle, false);
	CFRelease(path);
	if (!url) return false;

	CGImageSourceRef source = CGImageSourceCreateWithURL(url, nullptr);
	CFRelease(url);
	if (!source) return false;

	int orientation = 1;
	CFDictionaryRef properties = CGImageSourceCopyPropertiesAtIndex(source, 0, nullptr);
	if (properties)
	{
		CFNumberRef value = (CFNumberRef)CFDictionaryGetValue(properties, kCGImagePropertyOrientation);
		if (value) CFNumberGetValue(value, kCFNumberIntType, &orientation);
		CFRelease(properties);
	}

	CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, nullptr);
	CFRelease(source);
	if (!image) return false;

	const bool success = SetImage(*this, image);
	CGImageRelease(image);
	if (success)
	{
		m_FileInfo = std::move(info);
		m_ExifOrientation = orientation;
	}

	return success;
}

bool Bitmap::GetPixel(Canvas&, int px, int py, Gfx::Color& color)
{
	if (!m_Image || px < 0 || py < 0 || (uint32_t)px >= GetWidth() || (uint32_t)py >= GetHeight()) return false;

	CGImageRef part = CGImageCreateWithImageInRect(m_Image, CGRectMake(px, py, 1, 1));
	if (!part) return false;

	uint8_t pixel[4]{};
	CGContextRef context = CreateContext(pixel, 1, 1);
	if (context)
	{
		CGContextDrawImage(context, CGRectMake(0, 0, 1, 1), part);
		CGContextRelease(context);
	}

	CGImageRelease(part);
	if (!context) return false;

	// Convert the premultiplied RGB values back to straight color.
	const float alpha = pixel[3] / 255.0f;
	color = alpha > 0 ? Gfx::Color(pixel[0] / (float)pixel[3], pixel[1] / (float)pixel[3], pixel[2] / (float)pixel[3], alpha) : Gfx::Color{};
	return true;
}

}  // namespace Gfx
