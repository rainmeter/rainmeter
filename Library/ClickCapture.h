// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/Gfx/Types.h"
#include "Mouse.h"

class MeasureMouse;

namespace ClickCapture {

void Initialize();
bool Start(MeasureMouse* owner, const Gfx::Color& color, MOUSECURSOR cursorType);
void Stop(MeasureMouse* owner);
bool IsOwner(const MeasureMouse* owner);
bool IsOverlayWindow(HWND window);
void Reset();
void Finalize();

}  // namespace ClickCapture
