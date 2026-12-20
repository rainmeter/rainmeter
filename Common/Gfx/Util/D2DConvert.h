// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Types.h"
#include <d2d1_1.h>

namespace Gfx {

inline D2D1_COLOR_F ToD2D(Color c) { return { c.r, c.g, c.b, c.a }; }

}  // namespace Gfx
