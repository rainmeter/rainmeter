// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "../Common/Gfx/Types.h"
#include "Measure.h"
#include "Mouse.h"

class MeasureMouse : public Measure
{
public:
	MeasureMouse(Skin* skin, const WCHAR* name);
	virtual ~MeasureMouse();

	MeasureMouse(const MeasureMouse& other) = delete;
	MeasureMouse& operator=(MeasureMouse other) = delete;

	UINT GetTypeID() override { return TypeID<MeasureMouse>(); }

	bool ExecuteAction(MOUSEACTION action, POINT screenPos, MOUSEACTION fallback = MOUSEACTION_NONE);
	void CompleteScreenCapture(MOUSEACTION action, POINT screenPos);
	void ExecuteMoveActions(POINT screenPos);

	bool WantsDragCapture() const { return m_RequireDragging && m_Dragging; }
	void ClearCapture() { m_Dragging = false; }
	void Disable() override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override {}
	void Command(const UString& command) override;

private:
	void StartCapture();
	void StopCapture();
	bool IsActive();
	bool ShouldRunMoveAction();
	void ReplaceMouseVariables(UString& result, POINT screenPos) const;

	Mouse m_Mouse;
	MOUSECURSOR m_CaptureOverlayCursor = MOUSECURSOR_ARROW;
	Gfx::Color m_CaptureOverlayColor;
	UString m_MouseMoveAction;
	UString m_LeftDragAction;
	UString m_MiddleDragAction;
	UString m_RightDragAction;
	UString m_X1DragAction;
	UString m_X2DragAction;

	bool m_RelativeToSkin;
	bool m_RequireDragging;
	bool m_Dragging;
	UINT m_Delay;
	ULONGLONG m_LastMoveActionTime;
};
