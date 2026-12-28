// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Types.h"
#include "../Bitmap.h"

namespace Gfx {
namespace Util {

enum class FlipType : uint8_t
{
	None,
	Vertical,
	Horizontal,
	Both
};

class EffectStream
{
public:
	void Crop(const Canvas& canvas, const Gfx::Rect& crop);
	void Tint(const Canvas& canvas, const Gfx::ColorMatrix& matrix);
	void Rotate(const Canvas& canvas, const FLOAT& angle);
	void Flip(const Canvas& canvas, const FlipType& flipType);
	void ApplyExifOrientation(const Canvas& canvas);
	Bitmap* ToBitmap(Canvas& canvas, const Gfx::Size* imageSize);
	Gfx::Size GetSize(const Canvas& canvas);

private:
	friend class Canvas;
	friend class Bitmap;

	EffectStream(Gfx::Bitmap* base);

	void AddEffect(const Canvas& canvas, const IID& effectId);

	std::vector<Microsoft::WRL::ComPtr<ID2D1Effect>> m_Effects;
	Gfx::Bitmap* m_BaseImage;
};

}  // namespace Util
}  // namespace Gfx
