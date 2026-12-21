// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "EffectStream.h"

#import <CoreImage/CoreImage.h>

#include <cmath>
#include <memory>
#include <numbers>

namespace Gfx {
namespace Util {

struct EffectStream::State
{
	CIImage* image;
	bool changed = false;
};

namespace {

CIImage* Normalize(CIImage* image)
{
	// Transforms such as rotation can move the image away from the origin.
	const CGRect bounds = image.extent;
	return [image imageByApplyingTransform:CGAffineTransformMakeTranslation(-bounds.origin.x, -bounds.origin.y)];
}

CIContext* GetContext()
{
	static CIContext* context = []()
	{
		CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
		CIContext* result = [CIContext contextWithOptions:@{
			kCIContextWorkingColorSpace: (__bridge id)space,
			kCIContextOutputColorSpace: (__bridge id)space }];
		CGColorSpaceRelease(space);
		return result;
	}();

	return context;
}

}  // namespace

EffectStream::EffectStream(Bitmap* base) :
	m_State(std::make_unique<State>(State{ base->m_Image ? [CIImage imageWithCGImage:base->m_Image] : nil })),
	m_BaseImage(base)
{
}

EffectStream::~EffectStream() = default;

void EffectStream::Crop(const Canvas&, const Gfx::Rect& crop)
{
	if (!m_State->image) return;

	// Core Image uses a bottom-left origin. Convert the crop rectangle from skin coordinates.
	const CGRect bounds = m_State->image.extent;
	const CGRect rect = CGRectMake(crop.left, CGRectGetMaxY(bounds) - crop.bottom, crop.right - crop.left, crop.bottom - crop.top);
	if (CGRectIsEmpty(rect) || CGRectIsInfinite(rect)) return;

	// Preserve transparent pixels when the requested crop extends beyond the image.
	CIImage* transparent = [[CIImage imageWithColor:[CIColor colorWithRed:0 green:0 blue:0 alpha:0]] imageByCroppingToRect:rect];
	m_State->image = Normalize([[m_State->image imageByCompositingOverImage:transparent] imageByCroppingToRect:rect]);
	m_State->changed = true;
}

void EffectStream::Tint(const Canvas&, const Gfx::ColorMatrix& matrix)
{
	if (!m_State->image) return;

	// Rainmeter stores the coefficients for each output color channel in a column.
	auto vector = [&](int col)
	{
		return [CIVector vectorWithX:matrix[0][col] Y:matrix[1][col] Z:matrix[2][col] W:matrix[3][col]];
	};

	CIVector* bias = [CIVector vectorWithX:matrix[4][0] Y:matrix[4][1] Z:matrix[4][2] W:matrix[4][3]];
	const CGRect bounds = m_State->image.extent;

	CIImage* result = [m_State->image imageByApplyingFilter:@"CIColorMatrix" withInputParameters:@{
		@"inputRVector": vector(0),
		@"inputGVector": vector(1),
		@"inputBVector": vector(2),
		@"inputAVector": vector(3),
		@"inputBiasVector": bias }];

	m_State->image = [result imageByCroppingToRect:bounds];
	m_State->changed = true;
}

void EffectStream::Rotate(const Canvas&, const FLOAT& angle)
{
	if (!m_State->image || !std::isfinite(angle) || std::remainder(angle, 360.0f) == 0) return;

	// Reverse the rotation direction for Core Image's upward Y axis.
	const double radians = -std::remainder((double)angle, 360.0) * std::numbers::pi / 180.0;

	// Avoid extra pixels in the image bounds from rounding errors at right angles.
	const double c = std::abs(std::cos(radians)) < 1e-10 ? 0 : std::cos(radians);
	const double s = std::abs(std::sin(radians)) < 1e-10 ? 0 : std::sin(radians);

	m_State->image = Normalize([m_State->image imageByApplyingTransform:CGAffineTransformMake(c, s, -s, c, 0, 0)]);
	m_State->changed = true;
}

void EffectStream::Flip(const Canvas&, const FlipType& flipType)
{
	if (!m_State->image || flipType == FlipType::None) return;

	const bool horizontal = flipType == FlipType::Horizontal || flipType == FlipType::Both;
	const bool vertical = flipType == FlipType::Vertical || flipType == FlipType::Both;

	m_State->image = Normalize([m_State->image imageByApplyingTransform:CGAffineTransformMakeScale(horizontal ? -1 : 1, vertical ? -1 : 1)]);
	m_State->changed = true;
}

void EffectStream::ApplyExifOrientation(const Canvas&)
{
	const int orientation = m_BaseImage->GetOrientation();
	if (!m_State->image || orientation < 2 || orientation > 8) return;

	m_State->image = Normalize([m_State->image imageByApplyingOrientation:orientation]);
	m_State->changed = true;
}

Gfx::Size EffectStream::GetSize(const Canvas&)
{
	if (!m_State->image) return {};

	const CGRect rect = m_State->image.extent;
	return { (float)std::ceil(rect.size.width), (float)std::ceil(rect.size.height) };
}

Bitmap* EffectStream::ToBitmap(Canvas& canvas, const Gfx::Size* imageSize)
{
	if (!m_State->image) return nullptr;

	const auto size = imageSize ? *imageSize : GetSize(canvas);
	if (!std::isfinite(size.width) || !std::isfinite(size.height) ||
		size.width <= 0 || size.height <= 0 ||
		(double)size.width > UINT32_MAX || (double)size.height > UINT32_MAX) return nullptr;

	if (!m_State->changed && size.width == m_BaseImage->GetWidth() && size.height == m_BaseImage->GetHeight()) return m_BaseImage;

	// Anchor the output at the top left and pad any area outside the image with transparency.
	const CGRect rect = CGRectMake(0, CGRectGetMaxY(m_State->image.extent) - size.height, size.width, size.height);
	CIImage* transparent = [[CIImage imageWithColor:[CIColor colorWithRed:0 green:0 blue:0 alpha:0]] imageByCroppingToRect:rect];
	CIImage* image = [[m_State->image imageByCompositingOverImage:transparent] imageByCroppingToRect:rect];
	CGImageRef result = [GetContext() createCGImage:image fromRect:rect];
	if (!result) return nullptr;

	// The effects have already been applied, so the resulting bitmap has normal EXIF orientation.
	auto bitmap = std::make_unique<Bitmap>(m_BaseImage->GetPath(), 1, m_BaseImage->m_CreateAlphaMask);
	bitmap->m_FileInfo = m_BaseImage->m_FileInfo;
	const bool success = PlatformBitmap::SetImage(*bitmap, result);
	CGImageRelease(result);

	return success ? bitmap.release() : nullptr;
}

}  // namespace Util
}  // namespace Gfx
