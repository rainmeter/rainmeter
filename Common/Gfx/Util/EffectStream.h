// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Types.h"
#include "../Bitmap.h"
#include <memory>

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
	~EffectStream();
	EffectStream(const EffectStream&) = delete;
	EffectStream& operator=(const EffectStream&) = delete;

	void Crop(const Canvas& canvas, const Gfx::Rect& crop);
	void Tint(const Canvas& canvas, const Gfx::ColorMatrix& matrix);
	void Rotate(const Canvas& canvas, const FLOAT& angle);
	void Flip(const Canvas& canvas, const FlipType& flipType);
	void ApplyExifOrientation(const Canvas& canvas);
	Bitmap* ToBitmap(Canvas& canvas, const Gfx::Size* imageSize);
	Gfx::Size GetSize(const Canvas& canvas);

private:
	friend class Canvas;
	friend class Gfx::Bitmap;

	EffectStream(Gfx::Bitmap* base);

	struct State;
	std::unique_ptr<State> m_State;
	Gfx::Bitmap* m_BaseImage;
};

}  // namespace Util
}  // namespace Gfx
