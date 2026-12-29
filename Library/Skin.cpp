// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "../Common/InputUtil.h"
#include "../Common/IniFile.h"
#include "Skin.h"
#include "SkinDropTarget.h"
#include "Rainmeter.h"
#include "TrayIcon.h"
#include "System.h"
#include "WindowOcclusionTracker.h"
#include "MonitorUtil.h"
#include "Meter.h"
#include "Measure.h"
#include "DialogDebug.h"
#include "DialogManage.h"
#include "resource.h"
#include "Util.h"
#include "MeasureCalc.h"
#include "MeasureMouse.h"
#include "MeasureNet.h"
#include "MeasureInputText.h"
#include "MeasurePlugin.h"
#include "MeasureProcess.h"
#include "MeasureTime.h"
#include "MeterButton.h"
#include "MeterTextEdit.h"
#include "MeasureScript.h"
#include "MeasureSysInfo.h"
#include "GeneralImage.h"
#include "VersionInfo.h"
#include "../Common/DpiUtil.h"
#include "../Common/PathUtil.h"
#include "../Common/ScopedFunction.h"
#include "../Common/StringParser.h"
#include "../Common/StringUtil.h"
#include "../Common/Version.h"
#include "../Common/Gfx/Util/EffectStream.h"

#define ZPOS_FLAGS	(SWP_NOMOVE | SWP_NOSIZE | SWP_NOOWNERZORDER | SWP_NOACTIVATE | SWP_NOSENDCHANGING)

enum TIMER
{
	TIMER_METER = 1,
	TIMER_FADE = 2,
	TIMER_TRANSITION = 3,
	TIMER_DEACTIVATE = 4,
	TIMER_PREVENT_MOVE = 5,
	TIMER_CARET = 6,
	TIMER_WRITE_OPTIONS = 7,

	// Update this when adding a new timer.
	TIMER_MAX = 7
};

enum INTERVAL
{
	INTERVAL_METER = 1000,
	INTERVAL_FADE = 10,
	INTERVAL_TRANSITION = 100,
	INTERVAL_PREVENT_MOVE = 2000,
	INTERVAL_WRITE_OPTIONS = 10000
};

int Skin::c_InstanceCount = 0;
bool Skin::c_IsInSelectionMode = false;
HWND Skin::c_MouseInputWindow = nullptr;

const int g_SnapDistance = 10;

Skin::Skin(const UString& folderPath, const UString& file, const bool hasSettings) :
	m_FolderPath(folderPath),
	m_FileName(file),
	m_IsFirstRun(!hasSettings),
	m_Canvas(),
	m_MathParser(GetMathParserValue, this),
	m_Background(),
	m_BackgroundSize(),
	m_Window(),
	m_SelectionOverlay(),
	m_DropTarget(),
	m_PendingWriteOptions(0),
	m_DeferWriteOptions(false),
	m_WriteOptionsScheduled(false),
	m_SuspendResumeNotification(nullptr),
	m_Mouse(this),
	m_MouseOver(false),
	m_HasMouseScrollAction(false),
	m_CurrentSection(nullptr),
	m_BackgroundMargins(),
	m_DragMargins(),
	m_Position(),
	m_WindowW(),
	m_WindowH(),
	m_SkinW(),
	m_SkinH(),
	m_WindowMonitor(nullptr),
	m_WindowMonitorScreenBounds(),
	m_WindowMonitorWorkBounds(),
	m_PreventWindowMove(false),
	m_WindowDpi(USER_DEFAULT_SCREEN_DPI),
	m_DpiScale(1.0f),
	m_ZoomScale(1.0f),
	m_EffectiveScale(0.00001f),
	m_WindowDraggable(true),
	m_WindowUpdate(INTERVAL_METER),
	m_TransitionUpdate(INTERVAL_TRANSITION),
	m_DefaultUpdateDivider(1),
	m_ActiveTransition(false),
	m_HasNetMeasures(false),
	m_HasButtons(false),
	m_HasInputMeters(false),
	m_InputFocusMeter(nullptr),
	m_InputDragging(false),
	m_InputLastDoubleClickTime(0ULL),
	m_InputLastDoubleClickPos(),
	m_WindowHide(HIDEMODE_NONE),
	m_WindowStartHidden(false),
	m_SavePosition(false),			// Must be false
	m_SnapEdges(true),
	m_AlphaValue(255),
	m_FadeDuration(250),
	m_NewFadeDuration(-1),
	m_WindowZPosition(ZPOSITION_NORMAL),
	m_DynamicWindowSize(false),
	m_ClickThrough(false),
	m_KeepOnScreen(true),
	m_AutoSelectScreen(false),
	m_Dragging(false),
	m_MoveLoopEntered(false),
	m_SuppressMoveLoopClick(false),
	m_IgnoreDragRelease(false),
	m_DragStartValid(false),
	m_DragStartCursor(),
	m_DragStartWindowPos(),
	m_DragStartWindowSize(),
	m_DragCursorOffset(),
	m_DragCursorOffsetDpi(0),
	m_MouseMeasureCapture(false),
	m_BackgroundMode(BGMODE_IMAGE),
	m_SolidAngle(),
	m_SolidBevel(BEVELTYPE_NONE),
	m_BevelColor(Gfx::Color{}),
	m_BevelColor2(Gfx::Color{}),
	m_OldWindowDraggable(false),
	m_OldKeepOnScreen(false),
	m_OldClickThrough(false),
	m_SelectedColor(GetRainmeter().GetDefaultSelectionColor()),
	m_DragGroup(),
	m_Blur(false),
	m_BlurMode(BLURMODE_NONE),
	m_BlurRegion(),
	m_FadeStartTime(),
	m_FadeStartValue(),
	m_FadeEndValue(),
	m_ActiveFade(false),
	m_TransparencyValue(),
	m_State(STATE_INITIALIZING),
	m_InRefreshAction(false),
	m_Hidden(false),
	m_WindowOcclusionState(SkinWindowOcclusionState::Unknown),
	m_OcclusionTrackingDisabled(false),
	m_InvisibleUpdate(-1),
	m_LastUpdateTime(),
	m_SkippedUpdateCount(),
	m_HasPendingRedraw(false),
	m_ToolTipsDirty(false),
	m_ResizeWindow(RESIZEMODE_NONE),
	m_UpdateCounter(),
	m_MouseMoveCounter(),
	m_FontCollection(),
	m_ToolTipHidden(false),
	m_Favorite(false),
	m_ResetRelativeMeters(true),
	m_SolidColor(Gfx::Color(Gfx::Color::Gray)),
	m_SolidColor2(Gfx::Color(Gfx::Color::Gray))
{
	if (c_InstanceCount == 0)
	{
		WNDCLASSEX wc = { sizeof(WNDCLASSEX) };
		wc.style = CS_NOCLOSE | CS_DBLCLKS;
		wc.lpfnWndProc = InitialWndProc;
		wc.hInstance = GetRainmeter().GetModuleInstance();
		wc.hCursor = nullptr;  // The cursor should be controlled by using SetCursor() when needed.
		wc.lpszClassName = METERWINDOW_CLASS_NAME;
		RegisterClassEx(&wc);
	}

	++c_InstanceCount;
}

Skin::~Skin()
{
	m_State = STATE_CLOSING;

	if (!m_OnCloseAction.empty())
	{
		GetRainmeter().ExecuteCommand(m_OnCloseAction.c_str(), this);
	}

	Dispose(false);

	--c_InstanceCount;

	if (c_InstanceCount == 0)
	{
		UnregisterClass(METERWINDOW_CLASS_NAME, GetRainmeter().GetModuleInstance());
	}
}

void Skin::Dispose(bool refresh)
{
	KillTimer(m_Window, TIMER_METER);
	KillTimer(m_Window, TIMER_FADE);
	KillTimer(m_Window, TIMER_TRANSITION);
	KillTimer(m_Window, TIMER_PREVENT_MOVE);
	KillTimer(m_Window, TIMER_CARET);

	WriteDeferredOptions();

	m_ActiveFade = false;
	m_FadeStartTime = 0;

	UnregisterMouseInput();
	m_HasMouseScrollAction = false;

	// Cleared before the measures are destroyed so that ~MeasureMouse does not have to update
	// the capture state while |m_Measures| is being torn down.
	ClearMouseMeasureCapture();

	m_ActiveTransition = false;

	// Cleared before the meters are destroyed so the focus pointer cannot dangle.
	m_InputFocusMeter = nullptr;
	m_HasInputMeters = false;
	m_InputDragging = false;
	m_InputLastDoubleClickTime = 0ULL;

	m_MouseOver = false;
	SetMouseLeaveEvent(true);

	m_Parser.ClearSections();

	for (auto j = m_Meters.begin(); j != m_Meters.end(); ++j)
	{
		delete (*j);
	}
	m_Meters.clear();

	// Detached before deleting so that a measure destructor cannot observe already deleted
	// measures through |m_Measures|.
	auto measures = std::exchange(m_Measures, {});
	for (auto* measure : measures)
	{
		delete measure;
	}

	delete m_Background;
	m_Background = nullptr;

	m_BackgroundSize.cx = m_BackgroundSize.cy = 0L;
	m_BackgroundName.clear();

	if (m_BlurRegion)
	{
		DeleteObject(m_BlurRegion);
		m_BlurRegion = nullptr;
	}

	if (m_FontCollection)
	{
		delete m_FontCollection;
		m_FontCollection = nullptr;
	}

	if (!refresh)
	{
		m_DropTarget = nullptr;

		m_SelectionOverlay.reset();

		if (m_Window)
		{
			WindowOcclusionTracker::UntrackWindow(m_Window);
			DestroyWindow(m_Window);
		}
		m_Window = nullptr;
		if (m_SuspendResumeNotification)
		{
			UnregisterSuspendResumeNotification(m_SuspendResumeNotification);
		}
	}
}

void Skin::Initialize()
{
	m_Window = CreateWindowEx(
		WS_EX_LAYERED | WS_EX_TOOLWINDOW,
		METERWINDOW_CLASS_NAME,
		nullptr,
		WS_POPUP,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		nullptr,
		nullptr,
		GetRainmeter().GetModuleInstance(),
		this);

	setlocale(LC_NUMERIC, "C");

	UString title = GetRainmeter().GetSkinPath();
	title += m_FolderPath;
	title += '\\';
	title += m_FileName;
	SetWindowText(m_Window, title.c_str());

	WindowOcclusionTracker::TrackWindow(m_Window);

	// Mark the window to ignore the Aero peek
	IgnoreAeroPeek();

	const auto hr = m_Canvas.InitializeDeviceContextForWindow(m_Window);
	if (FAILED(hr))
	{
		LogErrorF(this, USTR("Render target initialization failed, error: %s (0x%08x)"), _com_error(hr).ErrorMessage(), hr);

		// Unload skin to prevent crashes
		Deactivate();
	}

	m_Favorite = GetRainmeter().IsSkinAFavorite(m_FolderPath, m_FileName);

	Refresh(true, true);
	// OnRefreshAction may have deactivated this skin and opened a replacement.
	if (IsClosing()) return;

	if (!m_WindowStartHidden)
	{
		if (m_WindowHide == HIDEMODE_FADEOUT)
		{
			FadeWindow(0, 255);
		}
		else
		{
			FadeWindow(0, m_AlphaValue);
		}
	}

	// Register to receive "PBT_APMRESUMEAUTOMATIC" power messages for some devices (ex. Microsoft Surface) that
	// utilize Connected Standby (InstantGo). Reference: OnWakeAction, OnPowerBroadcast
	if (m_Window)
	{
		m_SuspendResumeNotification = RegisterSuspendResumeNotification(m_Window, DEVICE_NOTIFY_WINDOW_HANDLE);
	}
}

bool Skin::ReinitializeCanvasDeviceContext()
{
	if (FAILED(m_Canvas.InitializeDeviceContextForWindow(m_Window)))
	{
		return false;
	}

	for (auto meter : m_Meters)
	{
		meter->ResizeContainerTextures();
	}

	return true;
}

void Skin::InvalidateDeviceResources()
{
	if (m_Background)
	{
		m_Background->InvalidateDeviceResources();
	}

	for (auto meter : m_Meters)
	{
		meter->InvalidateDeviceResources();
	}
}

void Skin::IgnoreAeroPeek()
{
	BOOL bValue = TRUE;
	DwmSetWindowAttribute(m_Window, DWMWA_EXCLUDED_FROM_PEEK, &bValue, sizeof(bValue));
}

void Skin::RegisterMouseInput()
{
	if (!m_HasMouseScrollAction || c_MouseInputWindow == m_Window) return;
	if (WindowFromPoint(System::GetCursorPosition()) != m_Window) return;

	RAWINPUTDEVICE rid = { 0 };
	rid.usUsagePage = 0x01;
	rid.usUsage = 0x02;  // HID mouse
	rid.dwFlags = RIDEV_INPUTSINK;
	rid.hwndTarget = m_Window;
	if (RegisterRawInputDevices(&rid, 1, sizeof(rid)))
	{
		c_MouseInputWindow = m_Window;
	}
}

void Skin::UnregisterMouseInput()
{
	// Windows keeps one mouse registration for the process. Another skin may already own it.
	if (!m_Window || c_MouseInputWindow != m_Window) return;

	RAWINPUTDEVICE rid = { 0 };
	rid.usUsagePage = 0x01;
	rid.usUsage = 0x02;  // HID mouse
	rid.dwFlags = RIDEV_REMOVE;
	RegisterRawInputDevices(&rid, 1, sizeof(rid));
	c_MouseInputWindow = nullptr;
}

Microsoft::WRL::ComPtr<SkinDropTarget> Skin::GetDropTarget()
{
	if (!m_DropTarget && m_Window)
	{
		Microsoft::WRL::ComPtr<SkinDropTarget> dropTarget;
		dropTarget.Attach(new SkinDropTarget(this));

		// Only store a raw pointer. When the last SkinDropTarget reference goes away, its
		// destructor will clear m_DropTarget.
		m_DropTarget = dropTarget.Get();

		return dropTarget;
	}

	return Microsoft::WRL::ComPtr<SkinDropTarget>(m_DropTarget);
}

void Skin::ClearDropTarget()
{
	m_DropTarget = nullptr;
}

void Skin::AddWindowExStyle(LONG_PTR flag)
{
	LONG_PTR style = GetWindowLongPtr(m_Window, GWL_EXSTYLE);
	if ((style & flag) == 0)
	{
		SetWindowLongPtr(m_Window, GWL_EXSTYLE, style | flag);
	}
}

void Skin::RemoveWindowExStyle(LONG_PTR flag)
{
	LONG_PTR style = GetWindowLongPtr(m_Window, GWL_EXSTYLE);
	if ((style & flag) != 0)
	{
		SetWindowLongPtr(m_Window, GWL_EXSTYLE, style & ~flag);
	}
}

void Skin::Deactivate()
{
	LogNoticeF(this, USTR("Deactivating skin"));

	UpdateFadeDuration();

	if (m_State == STATE_CLOSING) return;
	m_State = STATE_CLOSING;

	GetRainmeter().RemoveSkin(this);
	GetRainmeter().AddUnmanagedSkin(this);

	HideFade();
	SetTimer(m_Window, TIMER_DEACTIVATE, m_FadeDuration + 50, nullptr);
}

void Skin::Refresh(bool init, bool all)
{
	if (m_State == STATE_CLOSING) return;
	m_State = STATE_REFRESHING;

	GetRainmeter().SetCurrentParser(&m_Parser);

	LogNoticeF(this, USTR("Refreshing skin"));

	WriteDeferredOptions();

	SetResizeWindowMode(RESIZEMODE_RESET);

	if (!init)
	{
		Dispose(true);
	}

	if (m_OcclusionTrackingDisabled)
	{
		m_OcclusionTrackingDisabled = false;
		WindowOcclusionTracker::TrackWindow(m_Window);
	}

	ZPOSITION oldZPos = m_WindowZPosition;

	if (!ReadSkin())
	{
		GetRainmeter().DeactivateSkin(this, -1);
		return;
	}

	// ReadSkin() determines the final window size. Resolve the target monitor DPI again and cache
	// the monitor metrics before the initial draw.
	ComputePositionFromOptions(true);
	if (m_KeepOnScreen)
	{
		ClampPositionToScreenBounds(m_Position.GetSpace());
	}
	UpdateWindowMonitor();
	UpdateWindowBounds(SWP_NOSENDCHANGING);

	// Remove transparent flag
	RemoveWindowExStyle(WS_EX_TRANSPARENT);

	m_Hidden = m_WindowStartHidden;
	m_TransparencyValue = m_AlphaValue;

	Update({ .refresh = true });

	if (m_BlurMode == BLURMODE_NONE)
	{
		HideBlur();
	}
	else
	{
		ShowBlur();
	}

	ComputeOptionValueFromPosition();

	if (init)
	{
		ChangeSingleZPos(m_WindowZPosition, { .all = all });
	}
	else if (all || oldZPos != m_WindowZPosition)
	{
		ChangeZPos(m_WindowZPosition, all);
	}

	if (m_WindowUpdate >= 0)
	{
		SetTimer(m_Window, TIMER_METER, m_WindowUpdate, nullptr);
	}

	GetRainmeter().SetCurrentParser(nullptr);

	m_State = STATE_RUNNING;
	DialogDebug::OnSkinRefresh(this);

	if (!m_OnRefreshAction.empty())
	{
		const bool wasInRefreshAction = m_InRefreshAction;
		m_InRefreshAction = true;
		auto restore = Scoped([&] { m_InRefreshAction = wasInRefreshAction; });
		GetRainmeter().ExecuteCommand(m_OnRefreshAction.c_str(), this);
	}
}

void Skin::SetMouseLeaveEvent(bool cancel)
{
	if (!cancel && (!m_MouseOver || m_ClickThrough)) return;

	// Check whether the mouse event is set
	TRACKMOUSEEVENT tme = { sizeof(TRACKMOUSEEVENT) };
	tme.hwndTrack = m_Window;
	tme.dwFlags = TME_QUERY;

	if (TrackMouseEvent(&tme) != 0)
	{
		if (cancel)
		{
			if (tme.dwFlags == 0) return;
		}
		else
		{
			if (m_WindowDraggable)
			{
				if (tme.dwFlags == (TME_LEAVE | TME_NONCLIENT)) return;
			}
			else
			{
				if (tme.dwFlags == TME_LEAVE) return;
			}
		}
	}

	tme.cbSize = sizeof(TRACKMOUSEEVENT);
	tme.hwndTrack = m_Window;

	// Cancel the mouse event set before
	tme.dwFlags |= TME_CANCEL;
	TrackMouseEvent(&tme);

	if (cancel) return;

	// Set the mouse event
	tme.dwFlags = TME_LEAVE;
	if (m_WindowDraggable && !GetRainmeter().GetDisableDragging())
	{
		tme.dwFlags |= TME_NONCLIENT;
	}
	TrackMouseEvent(&tme);
}

POINT Skin::GetMouseMessageSkinPosition(UINT uMsg, LPARAM lParam) const
{
	POINT pos = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
	switch (uMsg)
	{
	case WM_NCMOUSEMOVE:
	case WM_NCLBUTTONDOWN:
	case WM_NCLBUTTONUP:
	case WM_NCLBUTTONDBLCLK:
	case WM_NCRBUTTONDOWN:
	case WM_NCRBUTTONUP:
	case WM_NCRBUTTONDBLCLK:
	case WM_NCMBUTTONDOWN:
	case WM_NCMBUTTONUP:
	case WM_NCMBUTTONDBLCLK:
	case WM_NCXBUTTONDOWN:
	case WM_NCXBUTTONUP:
	case WM_NCXBUTTONDBLCLK:
	case WM_MOUSEWHEEL:
	case WM_MOUSEHWHEEL:
		ScreenToClient(m_Window, &pos);
		break;
	}

	return PhysicalToLogical(pos);
}

SIZE Skin::GetZoomedWindowSize() const
{
	return { GetZoomedWindowW(), GetZoomedWindowH() };
}

int Skin::GetZoomedWindowW() const
{
	return (int)roundf((float)GetCurrentConfigW() * m_ZoomScale);
}

int Skin::GetZoomedWindowH() const
{
	return (int)roundf((float)GetCurrentConfigH() * m_ZoomScale);
}

int Skin::GetPhysicalWindowW(UINT dpi) const
{
	const float dpiScale = dpi ? (float)dpi / USER_DEFAULT_SCREEN_DPI : m_DpiScale;
	return (int)roundf((float)m_WindowW * dpiScale * m_ZoomScale);
}

int Skin::GetPhysicalWindowH(UINT dpi) const
{
	const float dpiScale = dpi ? (float)dpi / USER_DEFAULT_SCREEN_DPI : m_DpiScale;
	return (int)roundf((float)m_WindowH * dpiScale * m_ZoomScale);
}

RECT Skin::GetPhysicalWindowBounds() const
{
	const POINT pos = GetPositionAsPhysical();
	return {
		pos.x,
		pos.y,
		pos.x + GetPhysicalWindowW(),
		pos.y + GetPhysicalWindowH()
	};
}

POINT Skin::GetPositionAsPhysical() const
{
	return m_Position.AsPhysical(GetZoomedWindowSize());
}

POINT Skin::GetPositionAsVirtualized() const
{
	return m_Position.AsVirtualized(m_WindowMonitor);
}

int Skin::LogicalToPhysical(int value) const
{
	const float scaled = (float)value * m_EffectiveScale;
	return (int)((value >= 0) ? ceilf(scaled) : floorf(scaled));
}

RECT Skin::LogicalToPhysical(const RECT& rect) const
{
	return {
		(int)(rect.left * m_EffectiveScale),
		(int)(rect.top * m_EffectiveScale),
		(int)(rect.right * m_EffectiveScale),
		(int)(rect.bottom * m_EffectiveScale)
	};
}

POINT Skin::PhysicalToLogical(POINT point) const
{
	return {
		(int)floorf((float)point.x / m_EffectiveScale),
		(int)floorf((float)point.y / m_EffectiveScale)
	};
}

POINT Skin::PhysicalToRelativeLogical(POINT point) const
{
	const POINT windowPos = GetPositionAsPhysical();
	point.x -= windowPos.x;
	point.y -= windowPos.y;
	return PhysicalToLogical(point);
}

void Skin::UpdateWindowBounds(UINT flags)
{
	POINT pos;

	// SetWindowPos synchronously sends WM_MOVE. Preserve the virtualized position only if
	// snapping and screen limits leave it unchanged, so redraws use the actual window position.
	const bool restoreVirtualized = m_Position.IsVirtualized();
	POINT restorePos = {};
	bool dpiChanged = false;
	if (restoreVirtualized)
	{
		if (m_KeepOnScreen && (flags & (SWP_NOMOVE | SWP_NOSENDCHANGING)) == 0)
		{
			// A logical gap can select a different DPI than the monitor that physical clamping
			// moves the skin onto. Clamp before conversion to avoid switching DPI on every move.
			ClampPositionToScreenBounds(SkinPositionSpace::Virtualized);
		}

		restorePos = GetPositionAsVirtualized();
		UINT dpi = 0;
		pos = System::ConvertVirtualizedToPhysicalPosition(restorePos, GetZoomedWindowSize(), &dpi);

		// The conversion uses a DPI-unaware helper window and therefore selects the same
		// target DPI as legacy Rainmeter. Apply it before moving the actual window so its
		// center is evaluated using the target physical size in OnMove.
		dpiChanged = dpi != 0 && dpi != m_WindowDpi;
		if (dpiChanged) UpdateWindowDpi(dpi);
	}
	else
	{
		pos = GetPositionAsPhysical();
	}
	SetWindowPos(
		m_Window, nullptr, pos.x, pos.y, GetPhysicalWindowW(), GetPhysicalWindowH(),
		flags | SWP_NOZORDER | SWP_NOACTIVATE);
	if (restoreVirtualized)
	{
		RECT windowRect;
		if (GetWindowRect(m_Window, &windowRect) && (windowRect.left != pos.x || windowRect.top != pos.y))
		{
			m_Position.SetPhysical({ windowRect.left, windowRect.top }, SkinPositionOrigin::Options);
		}
		else
		{
			m_Position.SetVirtualized(restorePos, SkinPositionOrigin::Options);
		}

	}

	if (m_SelectionOverlay) m_SelectionOverlay->Update();
	if (dpiChanged && m_State == STATE_RUNNING) Redraw();
}

bool Skin::UpdateWindowMonitor(std::optional<POINT> center)
{
	if (!center)
	{
		const POINT pos = GetPositionAsPhysical();
		center = POINT { pos.x + GetPhysicalWindowW() / 2, pos.y + GetPhysicalWindowH() / 2 };
	}

	const auto* monitor = MonitorUtil::GetMultiMonitorInfo().GetFromPoint(*center);
	if (!monitor) return false;

	const bool changed =
		m_WindowMonitor != monitor->handle ||
		!EqualRect(&m_WindowMonitorScreenBounds, &monitor->screen) ||
		!EqualRect(&m_WindowMonitorWorkBounds, &monitor->work) ||
		m_WindowDpi != monitor->dpi;

	m_WindowMonitor = monitor->handle;
	m_WindowMonitorScreenBounds = monitor->screen;
	m_WindowMonitorWorkBounds = monitor->work;
	UpdateWindowDpi(monitor->dpi);
	return changed;
}

void Skin::UpdateWindowDpi(UINT dpi)
{
	if (dpi) m_WindowDpi = dpi;
	m_DpiScale = (float)m_WindowDpi / USER_DEFAULT_SCREEN_DPI;

	const auto oldEffectiveScale = m_EffectiveScale;
	m_EffectiveScale = m_ZoomScale * m_DpiScale;

	if (oldEffectiveScale != m_EffectiveScale)
	{
		MeasurePlugin::HandleSkinSettingChange(this, RmSkinSettingChange::Scale);
		MeasureInputText::HandleSkinScaleChange(this);
	}
}

void Skin::UpdateWindowDpiAndBounds(UINT dpi)
{
	UpdateWindowDpi(dpi);
	ComputePositionFromOptions();
	if (m_KeepOnScreen)
	{
		ClampPositionToScreenBounds(m_Position.GetSpace());
	}
	UpdateWindowBounds(SWP_NOSENDCHANGING);
}

void Skin::ClampPositionToScreenBounds(int& x, int& y, SkinPositionSpace posSpace, HMONITOR specificMonitor)
{
	const bool physical = posSpace == SkinPositionSpace::Physical;
	const int w = physical ? GetPhysicalWindowW() : GetZoomedWindowW();
	const int h = physical ? GetPhysicalWindowH() : GetZoomedWindowH();

	const auto& monitors = MonitorUtil::GetMultiMonitorInfo().monitors;

	// Check that the window is inside the screen area
	POINT pt = { x + w / 2, y + h / 2 };
	for (int i = 0; i < 5; ++i)
	{
		switch (i)
		{
		case 0:
			// Use initial value
			break;

		case 1:
			pt.x = x;
			pt.y = y;
			break;

		case 2:
			pt.x = x + w;
			pt.y = y + h;
			break;

		case 3:
			pt.x = x;
			pt.y = y + h;
			break;

		case 4:
			pt.x = x + w;
			pt.y = y;
			break;
		}

		for (const auto& monitor : monitors)
		{
			if (specificMonitor && monitor.handle != specificMonitor) continue;
			if (!monitor.active) continue;

			const RECT& r = physical ? monitor.screen : monitor.logicalScreen;
			if (pt.x >= r.left && pt.x < r.right && pt.y >= r.top && pt.y < r.bottom)
			{
				x = std::min(x, (int)r.right - w);
				x = std::max(x, (int)r.left);
				y = std::min(y, (int)r.bottom - h);
				y = std::max(y, (int)r.top);
				return;
			}
		}
	}

	// No monitor found for the window -> Use the default work area
	const int index = MonitorUtil::GetMultiMonitorInfo().primary - 1;
	const RECT& r = physical ? monitors[index].work : monitors[index].logicalWork;
	x = std::min(x, (int)r.right - w);
	x = std::max(x, (int)r.left);
	y = std::min(y, (int)r.bottom - h);
	y = std::max(y, (int)r.top);
}

POINT Skin::ClampPositionToScreenBounds(SkinPositionSpace posSpace, HMONITOR specificMonitor)
{
	const bool physical = posSpace == SkinPositionSpace::Physical;
	const POINT position = physical ? GetPositionAsPhysical() : GetPositionAsVirtualized();
	int x = position.x;
	int y = position.y;
	ClampPositionToScreenBounds(x, y, posSpace, specificMonitor);
	const POINT clampedPosition = { x, y };
	if (clampedPosition.x != position.x || clampedPosition.y != position.y)
	{
		if (physical)
		{
			m_Position.SetPhysical(clampedPosition, SkinPositionOrigin::Options);
		}
		else
		{
			m_Position.SetVirtualized(clampedPosition, SkinPositionOrigin::Options);
		}
	}
	return clampedPosition;
}

void Skin::MoveWindow(int x, int y, SkinPositionSpace posSpace)
{
	if (posSpace == SkinPositionSpace::Physical)
	{
		m_Position.SetPhysical({ x, y });
	}
	else
	{
		m_Position.SetVirtualized({ x, y });
	}
	UpdateWindowBounds(SWP_NOSIZE);
	SavePositionIfAppropriate();
}

void Skin::MoveSelectedWindow(int dx, int dy)
{
	const POINT pos = GetPositionAsPhysical();
	MoveWindow(pos.x + dx, pos.y + dy, SkinPositionSpace::Physical);
}

bool Skin::HasMixedDpi() const
{
	const auto& monitors = MonitorUtil::GetMultiMonitorInfo().monitors;
	return std::any_of(monitors.begin(), monitors.end(), [this](const MonitorInfo& monitor)
	{
		return monitor.active && monitor.dpi != m_WindowDpi;
	});
}

void Skin::NudgeSelectedSkins(int dx, int dy)
{
	if (!HasMixedDpi())
	{
		for (const auto& [_, skin] : GetRainmeter().GetAllSkins())
		{
			if (skin->IsSelected()) skin->MoveSelectedWindow(dx, dy);
		}
		return;
	}

	// Snapshot the shared edges before moving any window. A move can change its DPI
	// and size synchronously, even when the key only moves it by one pixel.
	std::vector<SkinSelectionOverlay::Nudge> selection;
	for (const auto& [_, skin] : GetRainmeter().GetAllSkins())
	{
		if (skin->IsSelected()) selection.push_back({ skin, skin->GetPhysicalWindowBounds() });
	}

	for (auto& item : selection)
	{
		for (const auto& other : selection)
		{
			if (&item != &other) item.CheckSharedEdge(other);
		}
	}

	// Move from left to right and top to bottom, regardless of which skin has focus.
	size_t remaining = selection.size();
	while (remaining)
	{
		const size_t previous = remaining;
		for (auto& item : selection)
		{
			if (item.moved) continue;

			const auto pos = item.GetPosition(dx, dy);
			if (!pos) continue;

			Skin* skin = item.skin;
			if (item.adjacent)
			{
				// Keep the top left fixed during the DPI change, including for the first skin.
				skin->m_SelectionDragAnchor = SkinSelectionOverlay::DragAnchor::Left;
				skin->MoveWindow(pos->x, pos->y, SkinPositionSpace::Physical);
				skin->m_SelectionDragAnchor = SkinSelectionOverlay::DragAnchor::None;
				item.resized = skin->GetPhysicalWindowBounds();
			}
			else
			{
				skin->MoveSelectedWindow(dx, dy);
			}

			item.moved = true;
			--remaining;
		}

		if (remaining == previous)
		{
			// A circular arrangement has no starting edge. Keep the original movement.
			for (const auto& item : selection)
			{
				if (!item.moved) item.skin->MoveSelectedWindow(dx, dy);
			}
			break;
		}
	}
}

void Skin::SelectSkinsGroup(const ankerl::unordered_dense::set<UString>& groups)
{
	for (const auto& group : groups)
	{
		if (m_DragGroup.BelongsToGroup(group))
		{
			Select();
			return;
		}
	}
}

void Skin::Select()
{
	if (IsSelected()) return;

	// Selection mode takes over the arrow keys to nudge the skin, so it cannot coexist with a caret.
	ClearInputFocus();

	m_SelectionOverlay = std::make_unique<SkinSelectionOverlay>(this);

	// When a skin is selected, it is implied that the purpose is to
	// move a skin(s) around the desktop, so temporarily set the following
	// settings to allow for easy movement of the selected skin(s).
	m_OldWindowDraggable = m_WindowDraggable;
	SetWindowDraggable(true);
	m_OldKeepOnScreen = m_KeepOnScreen;
	SetKeepOnScreen(false);
	m_OldClickThrough = m_ClickThrough;
	SetClickThrough(false);
	DialogManage::UpdateSelectedSkinOptions(this);

	// Disable each meter's tooltip
	for (const auto& meter : m_Meters) meter->DisableToolTip();

	Redraw();
}

void Skin::Deselect()
{
	if (!IsSelected()) return;

	// Reset the following options to their original state
	SetWindowDraggable(m_OldWindowDraggable);
	SetKeepOnScreen(m_OldKeepOnScreen);
	SetClickThrough(m_OldClickThrough);
	DialogManage::UpdateSelectedSkinOptions(this);

	m_SelectionOverlay.reset();

	WriteDeferredOptions();

	for (const auto& meter : m_Meters) meter->ResetToolTip();

	Redraw();
}

void Skin::DeselectSkinsIfAppropriate(HWND hwnd)
{
	// Do not deselect any skins if CTRL+ALT is pressed
	if (IsCtrlKeyDown() && IsAltKeyDown()) return;

	// If the window that gets focus is a Rainmeter skin that is
	// selected, then do not de-select any skins
	const auto skin = GetRainmeter().GetSkin(hwnd);
	if (skin && skin->IsSelected()) return;

	for (const auto& skins : GetRainmeter().GetAllSkins())
	{
		Skin* skin = skins.second;
		if (skin->IsSelected())
		{
			skin->Deselect();
		}
	}
}

void Skin::ChangeZPos(ZPOSITION zPos, bool all)
{
	HWND winPos = HWND_NOTOPMOST;
	m_WindowZPosition = zPos;

	if (zPos == ZPOSITION_ONTOPMOST) System::StartMouseTimer();

	switch (zPos)
	{
	case ZPOSITION_ONTOPMOST:
	case ZPOSITION_ONTOP:
		winPos = HWND_TOPMOST;
		break;

	case ZPOSITION_ONBOTTOM:
		if (all)
		{
			if (System::GetShowDesktop())
			{
				// Insert after the system window temporarily to keep order
				winPos = System::GetWindow();
			}
			else
			{
				// Insert after the helper window
				winPos = System::GetHelperWindow();
			}
		}
		else
		{
			winPos = HWND_BOTTOM;
		}
		break;

	case ZPOSITION_NORMAL:
		if (all || !GetRainmeter().IsNormalStayDesktop()) break;
	case ZPOSITION_ONDESKTOP:
		if (System::GetShowDesktop())
		{
			winPos = System::GetHelperWindow();

			if (all)
			{
				// Insert after the helper window
			}
			else
			{
				// Find the "backmost" topmost window
				while (winPos = ::GetNextWindow(winPos, GW_HWNDPREV))
				{
					if (GetWindowLongPtr(winPos, GWL_EXSTYLE) & WS_EX_TOPMOST)
					{
						// Insert after the found window
						if (FALSE != SetWindowPos(m_Window, winPos, 0, 0, 0, 0, ZPOS_FLAGS))
						{
							break;
						}
					}
				}
				return;
			}
		}
		else
		{
			if (all)
			{
				// Insert after the helper window
				winPos = System::GetHelperWindow();
			}
			else
			{
				winPos = HWND_BOTTOM;
			}
		}
		break;
	}

	SetWindowPos(m_Window, winPos, 0, 0, 0, 0, ZPOS_FLAGS);
}

void Skin::ChangeSingleZPos(ZPOSITION zPos, ZPosOptions options)
{
	if (zPos == ZPOSITION_NORMAL && GetRainmeter().IsNormalStayDesktop() && (!options.all || System::GetShowDesktop()))
	{
		m_WindowZPosition = zPos;

		// Set window on top of all other ZPOSITION_ONDESKTOP, ZPOSITION_BOTTOM, and ZPOSITION_NORMAL windows
		SetWindowPos(m_Window, System::GetBackmostTopWindow(), 0, 0, 0, 0, ZPOS_FLAGS);

		// Bring window on top of other application windows
		RaiseWindow(options.activate);
	}
	else
	{
		ChangeZPos(zPos, options.all);

		// ChangeZPos() only makes sure the window is in the right z-order band. Since
		// HWND_NOTOPMOST/HWND_TOPMOST do not move a window that is already in that band,
		// raise the window explicitly. Bottom-most windows are left alone as they are meant
		// to stay below everything else.
		if (zPos == ZPOSITION_NORMAL || zPos == ZPOSITION_ONTOP || zPos == ZPOSITION_ONTOPMOST)
		{
			RaiseWindow(options.activate);
		}
	}
}

void Skin::RaiseWindow(bool activate)
{
	// BringWindowToTop() also gives the window keyboard focus, which is what the user wants when
	// they pick a skin themselves.
	if (activate)
	{
		BringWindowToTop(m_Window);
		return;
	}

	// Every other raise happens on its own: a skin being loaded, or one popping up to act as a
	// tooltip. Those must not take focus away from what the user is typing into.
	SetWindowPos(m_Window, HWND_TOP, 0, 0, 0, 0, ZPOS_FLAGS);
}

// Runs the bang command with the given arguments.
// Correct number of arguments must be passed (or use Rainmeter::ExecuteBang).
void Skin::DoBang(Bang bang, const std::vector<UString>& args)
{
	const bool oldDeferOptionWrites = m_DeferWriteOptions;
	m_DeferWriteOptions = true;
	auto deferScope = Scoped([&] { m_DeferWriteOptions = oldDeferOptionWrites; });

	switch (bang)
	{
	case Bang::Refresh:
		// Refresh needs to be delayed since it crashes if done during Update()
		PostMessage(m_Window, WM_METERWINDOW_DELAYED_REFRESH, (WPARAM)nullptr, (LPARAM)nullptr);
		break;

	case Bang::Redraw:
		Redraw();
		break;

	case Bang::Update:
		KillTimer(m_Window, TIMER_METER);  // Kill timer temporarily
		Update({ .force = true });
		if (m_WindowUpdate >= 0)
		{
			SetTimer(m_Window, TIMER_METER, m_WindowUpdate, nullptr);
		}
		break;

	case Bang::SetUpdate:
		KillTimer(m_Window, TIMER_METER);
		m_WindowUpdate = std::max(m_Parser.ParseInt(args[0].c_str(), INTERVAL_METER), -1);
		if (m_WindowUpdate >= 0)
		{
			SetTimer(m_Window, TIMER_METER, m_WindowUpdate, nullptr);
		}
		break;

	case Bang::ForceEnableVisibleMode:
		DisableOcclusionTracking();
		break;

	case Bang::ShowBlur:
		ShowBlur();
		break;

	case Bang::HideBlur:
		HideBlur();
		break;

	case Bang::ToggleBlur:
		DoBang(IsBlur() ? Bang::HideBlur : Bang::ShowBlur, args);
		break;

	case Bang::AddBlur:
		ResizeBlur(args[0], RGN_OR);
		if (IsBlur()) ShowBlur();
		break;

	case Bang::RemoveBlur:
		ResizeBlur(args[0], RGN_DIFF);
		if (IsBlur()) ShowBlur();
		break;

	case Bang::ToggleMeter:
		ToggleMeter(args[0]);
		break;

	case Bang::ShowMeter:
		ShowMeter(args[0]);
		break;

	case Bang::HideMeter:
		HideMeter(args[0]);
		break;

	case Bang::UpdateMeter:
		UpdateMeter(args[0]);
		break;

	case Bang::ToggleMeterGroup:
		ToggleMeter(args[0], true);
		break;

	case Bang::ShowMeterGroup:
		ShowMeter(args[0], true);
		break;

	case Bang::HideMeterGroup:
		HideMeter(args[0], true);
		break;

	case Bang::UpdateMeterGroup:
		UpdateMeter(args[0], true);
		break;

	case Bang::DisableMouseAction:
		DisableMouseAction(args[0], args[1]);
		break;

	case Bang::ClearMouseAction:
		ClearMouseAction(args[0], args[1]);
		break;

	case Bang::EnableMouseAction:
		EnableMouseAction(args[0], args[1]);
		break;

	case Bang::ToggleMouseAction:
		ToggleMouseAction(args[0], args[1]);
		break;

	case Bang::DisableMouseActionGroup:
		DisableMouseAction(args[1], args[0], true);
		break;

	case Bang::ClearMouseActionGroup:
		ClearMouseAction(args[1], args[0], true);
		break;

	case Bang::EnableMouseActionGroup:
		EnableMouseAction(args[1], args[0], true);
		break;

	case Bang::ToggleMouseActionGroup:
		ToggleMouseAction(args[1], args[0], true);
		break;

	case Bang::DisableMouseActionSkinGroup:
		DisableMouseAction(USTR("Rainmeter"), args[0]);
		break;

	case Bang::ClearMouseActionSkinGroup:
		ClearMouseAction(USTR("Rainmeter"), args[0]);
		break;

	case Bang::EnableMouseActionSkinGroup:
		EnableMouseAction(USTR("Rainmeter"), args[0]);
		break;

	case Bang::ToggleMouseActionSkinGroup:
		ToggleMouseAction(USTR("Rainmeter"), args[0]);
		break;

	case Bang::ToggleMeasure:
		ToggleMeasure(args[0]);
		break;

	case Bang::EnableMeasure:
		EnableMeasure(args[0]);
		break;

	case Bang::DisableMeasure:
		DisableMeasure(args[0]);
		break;

	case Bang::PauseMeasure:
		PauseMeasure(args[0]);
		break;

	case Bang::UnpauseMeasure:
		UnpauseMeasure(args[0]);
		break;

	case Bang::TogglePauseMeasure:
		TogglePauseMeasure(args[0]);
		break;

	case Bang::UpdateMeasure:
		UpdateMeasure(args[0]);
		DialogDebug::UpdateMeasures(this);
		break;

	case Bang::CommandMeasure:
		CommandMeasure(args[0], args[1]);
		break;

	case Bang::DisableMeasureGroup:
		DisableMeasure(args[0], true);
		break;

	case Bang::ToggleMeasureGroup:
		ToggleMeasure(args[0], true);
		break;

	case Bang::EnableMeasureGroup:
		EnableMeasure(args[0], true);
		break;

	case Bang::PauseMeasureGroup:
		PauseMeasure(args[0], true);
		break;

	case Bang::UnpauseMeasureGroup:
		UnpauseMeasure(args[0], true);
		break;

	case Bang::TogglePauseMeasureGroup:
		TogglePauseMeasure(args[0], true);
		break;

	case Bang::UpdateMeasureGroup:
		UpdateMeasure(args[0], true);
		DialogDebug::UpdateMeasures(this);
		break;

	case Bang::CommandMeasureGroup:
		CommandMeasure(args[0], args[1], true);
		break;

	case Bang::Show:
		m_Hidden = false;
		ShowWindow(m_Window, SW_SHOWNOACTIVATE);
		UpdateWindowTransparency((m_WindowHide == HIDEMODE_FADEOUT) ? 255 : m_AlphaValue);
		break;

	case Bang::Hide:
		m_Hidden = true;
		ShowWindow(m_Window, SW_HIDE);
		break;

	case Bang::Toggle:
		DoBang(m_Hidden ? Bang::Show : Bang::Hide, args);
		break;

	case Bang::ShowFade:
		ShowFade();
		break;

	case Bang::HideFade:
		HideFade();
		break;

	case Bang::ToggleFade:
		DoBang(m_Hidden ? Bang::ShowFade : Bang::HideFade, args);
		break;

	case Bang::FadeDuration:
		{
			int duration = m_Parser.ParseInt(args[0].c_str(), 0);
			m_NewFadeDuration = std::max(duration, 0);
		}
		break;

	case Bang::Move:
		m_Position.GetX().SetWindowOption(ToUString(m_Parser.ParseInt(args[0].c_str(), 0) + m_Position.GetX().GetAnchorPos()));
		m_Position.GetY().SetWindowOption(ToUString(m_Parser.ParseInt(args[1].c_str(), 0) + m_Position.GetY().GetAnchorPos()));
		ComputePositionFromOptions();
		UpdateWindowBounds(SWP_NOSIZE);
		SavePositionIfAppropriate();
		break;

	case Bang::SetWindowPosition:
		m_Position.GetX().SetAuthoredWindowOption(m_Parser.ParseFormulaWithModifiers(args[0]));
		m_Position.GetY().SetAuthoredWindowOption(m_Parser.ParseFormulaWithModifiers(args[1]));

		if (args.size() == 4)
		{
			m_Position.GetX().SetAnchorOption(m_Parser.ParseFormulaWithModifiers(args[2]));
			m_Position.GetY().SetAnchorOption(m_Parser.ParseFormulaWithModifiers(args[3]));
			WriteOptions(OPTION_ANCHOR);
		}

		ComputePositionFromOptions();
		UpdateWindowBounds(SWP_NOSIZE);
		SavePositionIfAppropriate();
		break;

	case Bang::SetAnchor:
		m_Position.GetX().SetAnchorOption(m_Parser.ParseFormulaWithModifiers(args[0]));
		m_Position.GetY().SetAnchorOption(m_Parser.ParseFormulaWithModifiers(args[1]));
		WriteOptions(OPTION_ANCHOR);
		ComputePositionFromOptions();
		UpdateWindowBounds(SWP_NOSIZE);
		SavePositionIfAppropriate();
		break;

	case Bang::SetZoomFactor:
		if (_wcsicmp(args[0].c_str(), USTR("Default")) == 0)
		{
			ClearZoom();
		}
		else
		{
			SetZoom((int)roundf((float)m_Parser.ParseDouble(args[0].c_str(), 1.0) * 100.0f));
		}
		break;

	case Bang::ZPos:
		SetWindowZPosition((ZPOSITION)m_Parser.ParseInt(args[0].c_str(), 0));
		break;

	case Bang::ClickThrough:
		{
			int f = m_Parser.ParseInt(args[0].c_str(), 0);
			SetClickThrough((f == -1) ? !m_ClickThrough : f != 0);
		}
		break;

	case Bang::Draggable:
		{
			int f = m_Parser.ParseInt(args[0].c_str(), 0);
			SetWindowDraggable((f == -1) ? !m_WindowDraggable : f != 0);
		}
		break;

	case Bang::SnapEdges:
		{
			int f = m_Parser.ParseInt(args[0].c_str(), 0);
			SetSnapEdges((f == -1) ? !m_SnapEdges : f != 0);
		}
		break;

	case Bang::KeepOnScreen:
		{
			int f = m_Parser.ParseInt(args[0].c_str(), 0);
			SetKeepOnScreen((f == -1) ? !m_KeepOnScreen : f != 0);
		}
		break;

	case Bang::AutoSelectScreen:
		{
			int f = m_Parser.ParseInt(args[0].c_str(), 0);
			SetAutoSelectScreen((f == -1) ? !m_AutoSelectScreen : f != 0);
		}
		break;

	case Bang::SetTransparency:
		{
			const UString& arg = args[0];
			m_AlphaValue = m_Parser.ParseInt(arg.c_str(), 255);
			m_AlphaValue = std::max(m_AlphaValue, 0);
			m_AlphaValue = std::min(m_AlphaValue, 255);
			UpdateWindowTransparency(m_AlphaValue);
		}
		break;

	case Bang::MoveMeter:
		{
			int x = m_Parser.ParseInt(args[0].c_str(), 0);
			int y = m_Parser.ParseInt(args[1].c_str(), 0);
			MoveMeter(args[2], x, y);
		}
		break;

	case Bang::PluginBang:
		{
			UString arg = args[0];
			UString::size_type pos;
			while ((pos = arg.find(USTR('"'))) != UString::npos)
			{
				arg.erase(pos, 1);
			}

			UString measure;
			pos = arg.find(USTR(' '));
			if (pos != UString::npos)
			{
				measure.assign(arg, 0, pos);
				++pos;
			}
			else
			{
				measure = arg;
			}
			arg.erase(0, pos);

			if (!measure.empty())
			{
				Measure* m = GetMeasure(measure);
				if (m)
				{
					m->Command(arg);
					return;
				}

				LogWarningF(this, USTR("!PluginBang: [%s] not found"), measure.c_str());
			}
			else
			{
				LogErrorF(this, USTR("!PluginBang: Invalid parameters"));
			}
		}
		break;

	case Bang::SetVariable:
		SetVariable(args[0], args[1]);
		break;

	case Bang::SetOption:
		SetOption(args[0], args[1], args[2], false);
		break;

	case Bang::SetOptionGroup:
		SetOption(args[0], args[1], args[2], true);
		break;

	case Bang::SkinCustomMenu:
		Rainmeter::GetInstance().ShowSkinCustomContextMenu(System::GetCursorPosition(), this);
		break;
	}
}

void Skin::DoDelayedCommand(const WCHAR* command, UINT delay)
{
	static UINT_PTR id = TIMER_MAX;
	++id;
	SetTimer(m_Window, id, delay, nullptr);
	m_DelayedCommands.emplace(id, command);
}

void Skin::ShowBlur()
{
	SetBlur(true);

	// Check that Aero and transparency is enabled
	DWORD color = 0;
	BOOL opaque = FALSE;
	BOOL enabled = FALSE;

	if (DwmGetColorizationColor(&color, &opaque) != S_OK)
	{
		opaque = TRUE;
	}
	if (DwmIsCompositionEnabled(&enabled) != S_OK)
	{
		enabled = FALSE;
	}
	if (opaque || !enabled) return;

	if (m_BlurMode == BLURMODE_FULL)
	{
		if (m_BlurRegion) DeleteObject(m_BlurRegion);
		m_BlurRegion = CreateRectRgn(0, 0, GetPhysicalWindowW(), GetPhysicalWindowH());
	}

	BlurBehindWindow(TRUE);
}

void Skin::HideBlur()
{
	SetBlur(false);

	BlurBehindWindow(FALSE);
}

void Skin::ResizeBlur(const UString& arg, int mode)
{
	WCHAR* parseSz = _wcsdup(arg.c_str());
	int type = 0, x = 0, y = 0, w = 0, h = 0;

	WCHAR* context = nullptr;
	WCHAR* token = wcstok(parseSz, USTR(","), &context);
	if (token)
	{
		while (token[0] == USTR(' ')) ++token;
		type = m_Parser.ParseInt(token, 0);

		token = wcstok(nullptr, USTR(","), &context);
		if (token)
		{
			while (token[0] == USTR(' ')) ++token;
			x = m_Parser.ParseInt(token, 0);

			token = wcstok(nullptr, USTR(","), &context);
			if (token)
			{
				while (token[0] == USTR(' ')) ++token;
				y = m_Parser.ParseInt(token, 0);

				token = wcstok(nullptr, USTR(","), &context);
				if (token)
				{
					while (token[0] == USTR(' ')) ++token;
					w = m_Parser.ParseInt(token, 0);

					token = wcstok(nullptr, USTR(","), &context);
					if (token)
					{
						while (token[0] == USTR(' ')) ++token;
						h = m_Parser.ParseInt(token, 0);
					}
				}
			}
		}
	}

	if (w && h)
	{
		HRGN tempRegion = nullptr;
		const RECT rect = LogicalToPhysical({ x, y, w, h });

		switch (type)
		{
		case 1:
			tempRegion = CreateRectRgn(rect.left, rect.top, rect.right, rect.bottom);
			break;

		case 2:
			token = wcstok(nullptr, USTR(","), &context);
			if (token)
			{
				while (token[0] == USTR(' ')) ++token;
				const int r = LogicalToPhysical(m_Parser.ParseInt(token, 0));
				tempRegion = CreateRoundRectRgn(rect.left, rect.top, rect.right, rect.bottom, r, r);
			}
			break;

		case 3:
			tempRegion = CreateEllipticRgn(rect.left, rect.top, rect.right, rect.bottom);
			break;

		default:  // Unknown type
			free(parseSz);
			return;
		}

		CombineRgn(m_BlurRegion, m_BlurRegion, tempRegion, mode);
		DeleteObject(tempRegion);
	}
	free(parseSz);
}

bool CompareName(const Section* section, UStringView name)
{
	return StringUtil::EqualsIgnoreCase(section->GetOriginalName(), name);
}

bool CompareName(const Section* section, UStringView name, bool group)
{
	return (group) ? section->BelongsToGroup(name) : CompareName(section, name);
}

void Skin::ShowMeter(UStringView name, bool group)
{
	if (ConsumeGroupSelector(name)) group = true;

	std::vector<Meter*>::const_iterator j = m_Meters.begin();
	for ( ; j != m_Meters.end(); ++j)
	{
		if (CompareName((*j), name, group))
		{
			(*j)->Show();
			SetResizeWindowMode(RESIZEMODE_CHECK);	// Need to recalculate the window size
			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!ShowMeter: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::HideMeter(UStringView name, bool group)
{
	if (ConsumeGroupSelector(name)) group = true;

	std::vector<Meter*>::const_iterator j = m_Meters.begin();
	for ( ; j != m_Meters.end(); ++j)
	{
		if (CompareName((*j), name, group))
		{
			(*j)->Hide();
			SetResizeWindowMode(RESIZEMODE_CHECK);	// Need to recalculate the window size
			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!HideMeter: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::ToggleMeter(UStringView name, bool group)
{
	if (ConsumeGroupSelector(name)) group = true;

	std::vector<Meter*>::const_iterator j = m_Meters.begin();
	for ( ; j != m_Meters.end(); ++j)
	{
		if (CompareName((*j), name, group))
		{
			if ((*j)->IsHidden())
			{
				(*j)->Show();
			}
			else
			{
				(*j)->Hide();
			}
			SetResizeWindowMode(RESIZEMODE_CHECK);	// Need to recalculate the window size
			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!ToggleMeter: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::MoveMeter(UStringView name, int x, int y)
{
	std::vector<Meter*>::const_iterator j = m_Meters.begin();
	for ( ; j != m_Meters.end(); ++j)
	{
		if (CompareName((*j), name))
		{
			(*j)->SetX(x);
			(*j)->SetY(y);
			SetResizeWindowMode(RESIZEMODE_CHECK);	// Need to recalculate the window size
			return;
		}
	}

	LogErrorF(this, USTR("!MoveMeter: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::UpdateMeter(UStringView name, bool group)
{
	if (ConsumeGroupSelector(name)) group = true;
	bool all = false;

	if (!group && name == USTR("*"))
	{
		all = true;
		group = true;
	}

	bool bActiveTransition = false;
	bool bContinue = true;
	for (auto j = m_Meters.cbegin(); j != m_Meters.cend(); ++j)
	{
		if (all || (bContinue && CompareName((*j), name, group)))
		{
			if (UpdateMeter((*j), bActiveTransition, true))
			{
				(*j)->DoUpdateAction();
			}

			SetResizeWindowMode(RESIZEMODE_CHECK);	// Need to recalculate the window size
			if (!group)
			{
				bContinue = false;
				if (bActiveTransition) break;
			}
		}
		else
		{
			// Check for transitions
			if (!bActiveTransition && (*j)->HasActiveTransition())
			{
				bActiveTransition = true;
				if (!group && !bContinue) break;
			}
		}
	}

	// Post-updates
	PostUpdate(bActiveTransition);

	if (!group && bContinue) LogErrorF(this, USTR("!UpdateMeter: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::DisableMouseAction(UStringView name, const UString& options, bool group)
{
	bool all = false;

	if (StringUtil::EqualsIgnoreCase(name, USTR("Rainmeter")))
	{
		m_Mouse.DisableMouseAction(options);
		return;
	}

	if (ConsumeGroupSelector(name)) group = true;

	if (!group && name == USTR("*"))
	{
		all = true;
		group = true;
	}

	for (auto j = m_Meters.cbegin(); j != m_Meters.cend(); ++j)
	{
		if (all || CompareName((*j), name, group))
		{
			(*j)->DisableMouseAction(options);
			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!DisableMouseAction: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::ClearMouseAction(UStringView name, const UString& options, bool group)
{
	bool all = false;

	if (StringUtil::EqualsIgnoreCase(name, USTR("Rainmeter")))
	{
		m_Mouse.ClearMouseAction(options);
		return;
	}

	if (ConsumeGroupSelector(name)) group = true;

	if (!group && name == USTR("*"))
	{
		all = true;
		group = true;
	}

	for (auto j = m_Meters.cbegin(); j != m_Meters.cend(); ++j)
	{
		if (all || CompareName((*j), name, group))
		{
			(*j)->ClearMouseAction(options);
			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!ClearMouseAction: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::EnableMouseAction(UStringView name, const UString& options, bool group)
{
	bool all = false;

	if (StringUtil::EqualsIgnoreCase(name, USTR("Rainmeter")))
	{
		m_Mouse.EnableMouseAction(options);
		return;
	}

	if (ConsumeGroupSelector(name)) group = true;

	if (!group && name == USTR("*"))
	{
		all = true;
		group = true;
	}

	for (auto j = m_Meters.cbegin(); j != m_Meters.cend(); ++j)
	{
		if (all || CompareName((*j), name, group))
		{
			(*j)->EnableMouseAction(options);
			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!EnableMouseAction: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::ToggleMouseAction(UStringView name, const UString& options, bool group)
{
	bool all = false;

	if (StringUtil::EqualsIgnoreCase(name, USTR("Rainmeter")))
	{
		m_Mouse.ToggleMouseAction(options);
		return;
	}

	if (ConsumeGroupSelector(name)) group = true;

	if (!group && name == USTR("*"))
	{
		all = true;
		group = true;
	}

	for (auto j = m_Meters.cbegin(); j != m_Meters.cend(); ++j)
	{
		if (all || CompareName((*j), name, group))
		{
			(*j)->ToggleMouseAction(options);
			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!ToggleMouseAction: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::EnableMeasure(UStringView name, bool group)
{
	if (ConsumeGroupSelector(name)) group = true;

	std::vector<Measure*>::const_iterator i = m_Measures.begin();
	for ( ; i != m_Measures.end(); ++i)
	{
		if (CompareName((*i), name, group))
		{
			(*i)->Enable();
			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!EnableMeasure: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::DisableMeasure(UStringView name, bool group)
{
	if (ConsumeGroupSelector(name)) group = true;

	std::vector<Measure*>::const_iterator i = m_Measures.begin();
	for ( ; i != m_Measures.end(); ++i)
	{
		if (CompareName((*i), name, group))
		{
			(*i)->Disable();
			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!DisableMeasure: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::ToggleMeasure(UStringView name, bool group)
{
	if (ConsumeGroupSelector(name)) group = true;

	std::vector<Measure*>::const_iterator i = m_Measures.begin();
	for ( ; i != m_Measures.end(); ++i)
	{
		if (CompareName((*i), name, group))
		{
			if ((*i)->IsDisabled())
			{
				(*i)->Enable();
			}
			else
			{
				(*i)->Disable();
			}
			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!ToggleMeasure: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::PauseMeasure(UStringView name, bool group)
{
	if (ConsumeGroupSelector(name)) group = true;

	std::vector<Measure*>::const_iterator i = m_Measures.begin();
	for ( ; i != m_Measures.end(); ++i)
	{
		if (CompareName((*i), name, group))
		{
			(*i)->Pause();
			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!PauseMeasure: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::UnpauseMeasure(UStringView name, bool group)
{
	if (ConsumeGroupSelector(name)) group = true;

	std::vector<Measure*>::const_iterator i = m_Measures.begin();
	for ( ; i != m_Measures.end(); ++i)
	{
		if (CompareName((*i), name, group))
		{
			(*i)->Unpause();
			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!UnpauseMeasure: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::TogglePauseMeasure(UStringView name, bool group)
{
	if (ConsumeGroupSelector(name)) group = true;

	std::vector<Measure*>::const_iterator i = m_Measures.begin();
	for ( ; i != m_Measures.end(); ++i)
	{
		if (CompareName((*i), name, group))
		{
			if ((*i)->IsPaused())
			{
				(*i)->Unpause();
			}
			else
			{
				(*i)->Pause();
			}
			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!TogglePauseMeasure: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::UpdateMeasure(UStringView name, bool group)
{
	if (ConsumeGroupSelector(name)) group = true;
	bool all = false;

	if (!group && name == USTR("*"))
	{
		all = true;
		group = true;
	}

	bool bNetStats = m_HasNetMeasures;
	for (auto i = m_Measures.cbegin(); i != m_Measures.cend(); ++i)
	{
		if (all || CompareName((*i), name, group))
		{
			if (bNetStats && IsNetworkMeasure((*i)))
			{
				MeasureNet::UpdateIFTable();
				MeasureNet::UpdateStats();
				bNetStats = false;
			}

			if (UpdateMeasure((*i), true))
			{
				(*i)->DoUpdateAction();
				(*i)->DoChangeAction();
			}

			if (!group) return;
		}
	}

	if (!group) LogErrorF(this, USTR("!UpdateMeasure: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::CommandMeasure(UStringView name, const UString& command, bool group)
{
	if (ConsumeGroupSelector(name)) group = true;

	for (auto i = m_Measures.cbegin(); i != m_Measures.cend(); ++i)
	{
		if (CompareName((*i), name, group))
		{
			(*i)->Command(command);
			if (!group) return;
		}
	}

	if (!group) LogWarningF(this, USTR("!CommandMeasure: [%.*s] not found"), (int)name.length(), name.data());
}

void Skin::SetVariable(UStringView variable, UStringView value)
{
	double result = 0.0;
	if (m_Parser.ParseFormula(value, &result))
	{
		WCHAR buffer[256] = { 0 };
		int len = _snwprintf_s(buffer, _TRUNCATE, USTR("%.5f"), result);
		Measure::RemoveTrailingZero(buffer, len);

		m_Parser.SetVariable(variable, buffer);
	}
	else
	{
		m_Parser.SetVariable(variable, value);
	}
}

void Skin::SetOption(UStringView section, UStringView option, UStringView value, bool group)
{
	if (ConsumeGroupSelector(section)) group = true;

	auto setValue = [&](Section* section, UStringView option, UStringView value)
	{
		// Force DynamicVariables temporarily (until next ReadOptions()).
		section->SetDynamicVariables(true);

		if (value.empty())
		{
			m_Parser.DeleteValue(section->GetOriginalName(), option);
		}
		else
		{
			m_Parser.SetValue(section->GetOriginalName(), option, UString(value));
		}
	};

	if (group)
	{
		for (auto j = m_Meters.begin(); j != m_Meters.end(); ++j)
		{
			if ((*j)->BelongsToGroup(section))
			{
				setValue(*j, option, value);
			}
		}

		for (auto i = m_Measures.begin(); i != m_Measures.end(); ++i)
		{
			if ((*i)->BelongsToGroup(section))
			{
				setValue(*i, option, value);
			}
		}
	}
	else
	{
		Section* targetSection = GetSection(section);
		if (targetSection)
		{
			setValue(targetSection, option, value);
			return;
		}

		// ContextTitle and ContextAction in [Rainmeter] are dynamic
		if (StringUtil::EqualsIgnoreCase(section, USTR("Rainmeter")) &&
			StringUtil::EqualsIgnoreCase(option.substr(0, 7), USTR("Context")))
		{
			if (value.empty())
			{
				m_Parser.DeleteValue(section, option);
			}
			else
			{
				m_Parser.SetValue(section, option, UString(value));
			}
		}

		// Is it a style?
	}
}

void Skin::ComputePositionFromOptions(bool inheritMonitorDpi)
{
	const auto& monitorsInfo = MonitorUtil::GetMultiMonitorInfo();

	// NOTE(poiru): This is being done here for historical reasons. Probably should set these
	// somewhere else.
	if (m_SkinW > 0) m_WindowW = m_SkinW;
	if (m_SkinH > 0) m_WindowH = m_SkinH;

	const bool physical = SkinPosition::GetOptionSpace() == SkinPositionSpace::Physical;
	if (inheritMonitorDpi && physical)
	{
		UpdateWindowDpi(GetDpiForSystem());
	}

	const auto virtualizedPos = m_Position.ResolveVirtualizedPosition(m_WindowW, m_WindowH, physical ? m_EffectiveScale : m_ZoomScale, monitorsInfo);
	m_Position.SetVirtualized(virtualizedPos, SkinPositionOrigin::Options);

	if (inheritMonitorDpi && !physical)
	{
		UINT dpi = 0;
		System::ConvertVirtualizedToPhysicalPosition(virtualizedPos, GetZoomedWindowSize(), &dpi);
		UpdateWindowDpi(dpi);
	}
}

void Skin::ComputeOptionValueFromPosition()
{
	const auto& monitorsInfo = MonitorUtil::GetMultiMonitorInfo();
	const std::vector<MonitorInfo>& monitors = monitorsInfo.monitors;

	// Correct to auto-selected screen
	if (m_AutoSelectScreen)
	{
		const RECT rect = GetPhysicalWindowBounds();
		HMONITOR hMonitor = MonitorFromRect(&rect, MONITOR_DEFAULTTONEAREST);

		if (hMonitor != nullptr)
		{
			int screenIndex = 1;
			for (auto iter = monitors.cbegin(); iter != monitors.cend(); ++iter, ++screenIndex)
			{
				if ((*iter).active && (*iter).handle == hMonitor)
				{
					m_Position.SetMonitor(screenIndex, SkinPositionOrigin::Options);
					break;
				}
			}
		}
	}

	const bool physical = SkinPosition::GetOptionSpace() == SkinPositionSpace::Physical;
	m_Position.UpdateOptionValues(GetPositionAsVirtualized(), m_WindowW, m_WindowH, physical ? m_EffectiveScale : m_ZoomScale, monitorsInfo);
}

void Skin::ReadOptions(ConfigParser& parser, LPCWSTR section, bool isDefault)
{
	const auto sectionID = IniNameRegistry::FindSection(section);
	ReadOptions(parser, sectionID.value_or(IniSectionID{}), isDefault);
}

void Skin::ReadOptions(ConfigParser& parser, IniSectionID section, bool isDefault)
{
	auto reader = parser.GetOptionReader(parser.FindSectionName(section), section);
	const WCHAR* iniFile = GetRainmeter().GetIniFile().c_str();
	const WCHAR* config = m_FolderPath.c_str();

	WCHAR buffer[32] = { 0 };
	std::optional<IniFile::Writer> ini;
	if (isDefault) ini.emplace(iniFile);

	auto makeKey = [&](LPCWSTR key) -> LPCWSTR
	{
		_snwprintf_s(buffer, _TRUNCATE, USTR("%s%s"), isDefault ? USTR("Default") : USTR(""), key);
		return buffer;
	};

	auto writeDefaultString = [&](LPCWSTR key, LPCWSTR value)
	{
		if (reader.GetLastValueDefined())
		{
			ini->WriteKey(config, key, value);
		}
	};

	auto writeDefaultInt = [&](LPCWSTR key, int value)
	{
		if (reader.GetLastValueDefined())
		{
			_itow_s(value, buffer, 10);
			ini->WriteKey(config, key, buffer);
		}
	};

	INT writeFlags = 0;
	auto addWriteFlag = [&](INT flag)
	{
		if (reader.GetLastDefaultUsed())
		{
			writeFlags |= flag;
		}
	};

	// Check if the window position should be read as a formula
	UString windowX;
	reader.ReadString(windowX, makeKey(USTR("WindowX")), USTR("0"));
	isDefault ? writeDefaultString(USTR("WindowX"), windowX.c_str()) : addWriteFlag(OPTION_POSITION);
	m_Position.GetX().SetAuthoredWindowOption(parser.ParseFormulaWithModifiers(windowX));

	UString windowY;
	reader.ReadString(windowY, makeKey(USTR("WindowY")), USTR("0"));
	isDefault ? writeDefaultString(USTR("WindowY"), windowY.c_str()) : addWriteFlag(OPTION_POSITION);
	m_Position.GetY().SetAuthoredWindowOption(parser.ParseFormulaWithModifiers(windowY));

	UString anchorX;
	reader.ReadString(anchorX, makeKey(USTR("AnchorX")), USTR("0"));
	if (isDefault) writeDefaultString(USTR("AnchorX"), anchorX.c_str());
	m_Position.GetX().SetAnchorOption(parser.ParseFormulaWithModifiers(anchorX));

	UString anchorY;
	reader.ReadString(anchorY, makeKey(USTR("AnchorY")), USTR("0"));
	if (isDefault) writeDefaultString(USTR("AnchorY"), anchorY.c_str());
	m_Position.GetY().SetAnchorOption(parser.ParseFormulaWithModifiers(anchorY));

	int zPos = reader.ReadInt(makeKey(USTR("AlwaysOnTop")), ZPOSITION_NORMAL);
	isDefault ? writeDefaultInt(USTR("AlwaysOnTop"), zPos) : addWriteFlag(OPTION_ALWAYSONTOP);
	m_WindowZPosition = (zPos >= ZPOSITION_ONDESKTOP && zPos <= ZPOSITION_ONTOPMOST) ? (ZPOSITION)zPos : ZPOSITION_NORMAL;

	int hideMode = reader.ReadInt(makeKey(USTR("HideOnMouseOver")), HIDEMODE_NONE);  // Deprecated
	const auto hideOnMouseOverDefined = reader.GetLastValueDefined();
	hideMode = reader.ReadInt(makeKey(USTR("OnHover")), hideMode);
	if (isDefault && (!reader.GetLastDefaultUsed() || hideOnMouseOverDefined))
	{
		_itow_s(hideMode, buffer, 10);
		ini->WriteKey(config, USTR("OnHover"), buffer);
	}
	m_WindowHide = (hideMode >= HIDEMODE_NONE && hideMode <= HIDEMODE_FADEOUT) ? (HIDEMODE)hideMode : HIDEMODE_NONE;

	m_WindowDraggable = reader.ReadBool(makeKey(USTR("Draggable")), true);
	isDefault ? writeDefaultString(USTR("Draggable"), m_WindowDraggable ? USTR("1") : USTR("0")) : addWriteFlag(OPTION_DRAGGABLE);

	m_SnapEdges = reader.ReadBool(makeKey(USTR("SnapEdges")), true);
	isDefault ? writeDefaultString(USTR("SnapEdges"), m_SnapEdges ? USTR("1") : USTR("0")) : addWriteFlag(OPTION_SNAPEDGES);

	m_ClickThrough = reader.ReadBool(makeKey(USTR("ClickThrough")), false);
	isDefault ? writeDefaultString(USTR("ClickThrough"), m_ClickThrough ? USTR("1") : USTR("0")) : addWriteFlag(OPTION_CLICKTHROUGH);

	m_KeepOnScreen = reader.ReadBool(makeKey(USTR("KeepOnScreen")), true);
	isDefault ? writeDefaultString(USTR("KeepOnScreen"), m_KeepOnScreen ? USTR("1") : USTR("0")) : addWriteFlag(OPTION_KEEPONSCREEN);

	m_SavePosition = reader.ReadBool(makeKey(USTR("SavePosition")), true);
	if (isDefault) writeDefaultString(USTR("SavePosition"), m_SavePosition ? USTR("1") : USTR("0"));

	m_WindowStartHidden = reader.ReadBool(makeKey(USTR("StartHidden")), false);
	if (isDefault) writeDefaultString(USTR("StartHidden"), m_WindowStartHidden ? USTR("1") : USTR("0"));

	m_AutoSelectScreen = reader.ReadBool(makeKey(USTR("AutoSelectScreen")), false);
	if (isDefault) writeDefaultString(USTR("AutoSelectScreen"), m_AutoSelectScreen ? USTR("1") : USTR("0"));

	if (!isDefault)
	{
		const int zoom = std::clamp(reader.ReadInt<"Zoom">(100), 10, 500);
		m_Zoom = reader.GetLastDefaultUsed() ? std::nullopt : std::optional<int>(zoom);
		UpdateZoom();
	}

	m_AlphaValue = reader.ReadInt(makeKey(USTR("AlphaValue")), 255);
	m_AlphaValue = std::max(m_AlphaValue, 0);
	m_AlphaValue = std::min(m_AlphaValue, 255);
	if (isDefault) writeDefaultInt(USTR("AlphaValue"), m_AlphaValue);

	m_FadeDuration = reader.ReadInt(makeKey(USTR("FadeDuration")), 250);
	m_FadeDuration = std::max(m_FadeDuration, 0);
	if (isDefault) writeDefaultInt(USTR("FadeDuration"), m_FadeDuration);
	if (ini) ini->Save();

	if (!isDefault)
	{
		reader.ReadString<"Group">(m_SkinGroup, USTR(""));  // |DefaultGroup| not supported

		const UString dragGroup = reader.ReadString<"DragGroup">(USTR(""));  // |DefaultDragGroup| not supported
		m_DragGroup.InitializeGroup(dragGroup);

		// Set screen position variables temporarily
		ComputePositionFromOptions(true);

		if (writeFlags != 0)
		{
			WriteOptions(writeFlags);
		}
	}
}

void Skin::WriteOptions(INT setting)
{
	if (setting & OPTION_POSITION)
	{
		ComputeOptionValueFromPosition();
	}

	if (IsSelected() || m_DeferWriteOptions)
	{
		m_PendingWriteOptions |= setting;
		if (setting != OPTION_ALL)
		{
			DialogManage::UpdateSkins(this);
		}

		if (m_DeferWriteOptions && !m_WriteOptionsScheduled)
		{
			m_WriteOptionsScheduled = true;

			SetTimer(m_Window, TIMER_WRITE_OPTIONS, INTERVAL_WRITE_OPTIONS, [](HWND window, UINT, UINT_PTR timerId, DWORD)
				{
					auto* skin = (Skin*)GetWindowLongPtr(window, GWLP_USERDATA);
					if (skin) skin->WriteDeferredOptions();
				});
		}

		return;
	}

	const WCHAR* iniFile = GetRainmeter().GetIniFile().c_str();

	if (*iniFile)
	{
		WCHAR buffer[32] = { 0 };
		const WCHAR* section = m_FolderPath.c_str();
		IniFile::Writer ini(iniFile);

		if (setting != OPTION_ALL)
		{
			DialogManage::UpdateSkins(this);
		}

		if (setting & OPTION_ANCHOR)
		{
			ini.WriteKey(section, USTR("AnchorX"), m_Position.GetX().GetAnchorOption());
			ini.WriteKey(section, USTR("AnchorY"), m_Position.GetY().GetAnchorOption());
		}

		if (setting & OPTION_POSITION)
		{
			if (m_SavePosition)
			{
				ini.WriteKey(section, USTR("WindowX"), m_Position.GetX().GetWindowOptionToSave());
				ini.WriteKey(section, USTR("WindowY"), m_Position.GetY().GetWindowOptionToSave());
			}

			if (setting == OPTION_POSITION)
			{
				ini.Save();
				return;
			}
		}

		if (setting & OPTION_ALPHAVALUE)
		{
			_itow_s(m_AlphaValue, buffer, 10);
			ini.WriteKey(section, USTR("AlphaValue"), buffer);
		}

		if (setting & OPTION_ZOOM)
		{
			if (!m_Zoom)
			{
				ini.DeleteKey(section, USTR("Zoom"));
			}
			else
			{
				_itow_s(*m_Zoom, buffer, 10);
				ini.WriteKey(section, USTR("Zoom"), buffer);
			}
		}

		if (setting & OPTION_FADEDURATION)
		{
			_itow_s(m_FadeDuration, buffer, 10);
			ini.WriteKey(section, USTR("FadeDuration"), buffer);
		}

		if (setting & OPTION_CLICKTHROUGH)
		{
			ini.WriteKey(section, USTR("ClickThrough"), m_ClickThrough ? USTR("1") : USTR("0"));
		}

		if (setting & OPTION_DRAGGABLE)
		{
			ini.WriteKey(section, USTR("Draggable"), m_WindowDraggable ? USTR("1") : USTR("0"));
		}

		if (setting & OPTION_ONHOVER)
		{
			// "HideOnMouseOver" is now deprecated, remove the key
			ini.DeleteKey(section, USTR("HideOnMouseOver"));

			_itow_s(m_WindowHide, buffer, 10);
			ini.WriteKey(section, USTR("OnHover"), buffer);
		}

		if (setting & OPTION_SAVEPOSITION)
		{
			ini.WriteKey(section, USTR("SavePosition"), m_SavePosition ? USTR("1") : USTR("0"));
		}

		if (setting & OPTION_SNAPEDGES)
		{
			ini.WriteKey(section, USTR("SnapEdges"), m_SnapEdges ? USTR("1") : USTR("0"));
		}

		if (setting & OPTION_KEEPONSCREEN)
		{
			ini.WriteKey(section, USTR("KeepOnScreen"), m_KeepOnScreen ? USTR("1") : USTR("0"));
		}

		if (setting & OPTION_AUTOSELECTSCREEN)
		{
			ini.WriteKey(section, USTR("AutoSelectScreen"), m_AutoSelectScreen ? USTR("1") : USTR("0"));
		}

		if (setting & OPTION_ALWAYSONTOP)
		{
			_itow_s(m_WindowZPosition, buffer, 10);
			ini.WriteKey(section, USTR("AlwaysOnTop"), buffer);
		}

		ini.Save();
	}
}

void Skin::WriteDeferredOptions()
{
	KillTimer(m_Window, TIMER_WRITE_OPTIONS);
	m_WriteOptionsScheduled = false;

	if (m_PendingWriteOptions != 0)
	{
		WriteOptions(m_PendingWriteOptions);
		m_PendingWriteOptions = 0;
	}
}

void Skin::ReadUpdateOption(ConfigParser::OptionReader& reader)
{
	const auto skipWS = StringParser::SkipWhitespace;
	const MathParser& mathParser = m_Parser.GetMathParser();
	const UString& update = reader.ReadString<"Update">(USTR(""));
	StringParser updateParser(update);

	m_WindowUpdate = updateParser.ConsumeIntOrFormula(mathParser, skipWS).value_or(INTERVAL_METER);
	m_InvisibleUpdate = -1;

	if (updateParser.IsConsumed()) return;

	if (updateParser.Consume(USTR('|'), skipWS) && updateParser.Consume(USTR("Invisible"), skipWS))
	{
		const auto invisibleUpdate = updateParser.ConsumeRestIntOrFormula(mathParser, skipWS);
		if (invisibleUpdate)
		{
			m_InvisibleUpdate = std::max(invisibleUpdate.value(), 0);
			return;
		}
	}

	LogErrorF(this, USTR("Invalid Update: %s"), update.c_str());
}

bool Skin::ReadSkin()
{
	// If this is a refresh, we need to reset auto-sized window dimensions from the previous state.
	m_WindowW = 0;
	m_WindowH = 0;

	WCHAR buffer[128] = { 0 };
	UString iniFile = GetFilePath();

	// Verify whether the file exists
	if (_waccess_s(iniFile.c_str(), 0) != 0)
	{
		UString message = GetFormattedString(IDS_UnableToRefreshSkin, m_FolderPath.c_str(), m_FileName.c_str());
		GetRainmeter().ShowMessage(m_Window, message.c_str(), MB_OK | MB_ICONEXCLAMATION);
		return false;
	}

	m_ResourcesPath = GetRootPath() + USTR("@Resources\\");
	const bool hasResourcesFolder = (_waccess_s(m_ResourcesPath.c_str(), 0) == 0);

	m_Parser.Initialize(iniFile, this, nullptr);

	const auto rainmeterID = IniNameRegistry::InternSection<"Rainmeter">();
	auto reader = m_Parser.GetOptionReader(USTR("Rainmeter"), rainmeterID);

	const int syntaxVersion = reader.ReadInt<"SyntaxVersion">(1);
	if (syntaxVersion > 2)
	{
		UString text = GetFormattedString(IDS_NewVersionRequired, m_FolderPath.c_str(), m_FileName.c_str(), USTR("5.1"));
		GetRainmeter().ShowMessage(m_Window, text.c_str(), MB_OK | MB_ICONEXCLAMATION);
		return false;
	}
	m_Parser.SetSyntaxVersion(syntaxVersion);

	// Read any default settings from the skin (ie. DefaultWindowX, DefaultWindowY, etc.)
	if (m_IsFirstRun)
	{
		ReadOptions(m_Parser, rainmeterID, true);
		m_IsFirstRun = false;
	}

	// Read options from Rainmeter.ini
	{
		ConfigParser parser;
		parser.Initialize(GetRainmeter().GetIniFile(), nullptr, m_FolderPath.c_str());

		ReadOptions(parser, m_FolderPath.c_str(), false);
	}

	m_Canvas.SetAccurateText(syntaxVersion >= 2 || reader.ReadBool<"AccurateText">(false));

	// Gotta have some kind of buffer during initialization
	m_Canvas.Resize(1, 1);

	// Check the version
	UString appVersion = reader.ReadString<"AppVersion">(USTR("0"));
	if (appVersion.find(USTR('.')) == UString::npos)
	{
		const UINT packedVersion = reader.ReadUInt<"AppVersion">(0);
		if (packedVersion % 1000 != 0)
		{
			_snwprintf_s(buffer, _TRUNCATE, USTR("%u.%u.%u"), packedVersion / 1000000, (packedVersion / 1000) % 1000, packedVersion % 1000);
		}
		else
		{
			_snwprintf_s(buffer, _TRUNCATE, USTR("%u.%u"), packedVersion / 1000000, (packedVersion / 1000) % 1000);
		}

		appVersion = buffer;
	}

	VersionHelper::Version requiredVersion(appVersion);
	VersionHelper::Version rainmeterVersion(fmt::format(USTR("{}.{}"), VersionInfo::GetAppVersion(), VersionInfo::GetRevision()));
	if (requiredVersion.IsValid() && requiredVersion > rainmeterVersion)
	{
		UString text = GetFormattedString(IDS_NewVersionRequired, m_FolderPath.c_str(), m_FileName.c_str(), appVersion.c_str());
		GetRainmeter().ShowMessage(m_Window, text.c_str(), MB_OK | MB_ICONEXCLAMATION);
		return false;
	}

	m_SkinW = reader.ReadInt<"SkinWidth">(0);
	m_SkinH = reader.ReadInt<"SkinHeight">(0);

	m_WindowW = m_SkinW;
	m_WindowH = m_SkinH;

	// Global settings
	const UString& group = reader.ReadString<"Group">(USTR(""));
	if (!group.empty())
	{
		m_SkinGroup += USTR('|');
		m_SkinGroup += group;
	}
	InitializeGroup(m_SkinGroup);

	const UString dragGroup = reader.ReadString<"DragGroup">(USTR(""));
	m_DragGroup.AddToGroup(dragGroup);

	static const RECT defMargins = { 0 };
	m_BackgroundMargins = reader.ReadRECT<"BackgroundMargins">(defMargins);
	m_DragMargins = reader.ReadRECT<"DragMargins">(defMargins);

	m_BackgroundMode = (BGMODE)reader.ReadInt<"BackgroundMode">(BGMODE_IMAGE);
	m_SolidBevel = (BEVELTYPE)reader.ReadInt<"BevelType">(BEVELTYPE_NONE);
	m_BevelColor = reader.ReadColor<"BevelColor">(Gfx::Color(Gfx::Color::White));
	m_BevelColor2 = reader.ReadColor<"BevelColor2">(Gfx::Color(Gfx::Color::Black));

	m_SolidColor = reader.ReadColor<"SolidColor">(Gfx::Color(Gfx::Color::Gray));
	m_SolidColor2 = reader.ReadColor<"SolidColor2">(m_SolidColor);
	m_SolidAngle = (FLOAT)reader.ReadFloat<"GradientAngle">(0.0);

	m_DynamicWindowSize = reader.ReadBool<"DynamicWindowSize">(false);

	if (m_BackgroundMode == BGMODE_IMAGE || m_BackgroundMode == BGMODE_SCALED_IMAGE || m_BackgroundMode == BGMODE_TILED_IMAGE)
	{
		reader.ReadString<"Background">(m_BackgroundName, USTR(""));
		if (!m_BackgroundName.empty())
		{
			MakePathAbsolute(m_BackgroundName);
		}
		else
		{
			m_BackgroundMode = BGMODE_COPY;
		}
	}

	auto& selectionColor = GetRainmeter().GetDefaultSelectionColor();
	m_SelectedColor = reader.ReadColor<"SelectedColor">(selectionColor);

	m_Mouse.ReadOptions(m_Parser, reader, true);

	reader.ReadActionString<"OnRefreshAction">(m_OnRefreshAction);
	reader.ReadActionString<"OnCloseAction">(m_OnCloseAction);
	reader.ReadActionString<"OnFocusAction">(m_OnFocusAction);
	reader.ReadActionString<"OnUnfocusAction">(m_OnUnfocusAction);
	reader.ReadActionString<"OnUpdateAction">(m_OnUpdateAction);
	reader.ReadActionString<"OnWakeAction">(m_OnWakeAction);
	reader.ReadActionString<"OnDisplayMetricsChangeAction">(m_OnDisplayMetricsChangeAction);
	reader.ReadActionString<"OnVisibilityChangeAction">(m_OnVisibilityChangeAction);

	ReadUpdateOption(reader);

	m_TransitionUpdate = reader.ReadInt<"TransitionUpdate">(INTERVAL_TRANSITION);
	m_DefaultUpdateDivider = reader.ReadInt<"DefaultUpdateDivider">(1);
	m_ToolTipHidden = reader.ReadBool<"ToolTipHidden">(false);

	if (!reader.ReadString<"UpdateMode">(USTR("")).empty())
	{
		LogWarningF(this, USTR("UpdateMode is no longer supported, see pre-release notes"));
	}

	if (reader.ReadBool<"Blur">(false))
	{
		const WCHAR* blurRegion = reader.ReadString<"BlurRegion">(USTR(""), { .sectionVariables = false }).c_str();

		if (*blurRegion)
		{
			m_BlurMode = BLURMODE_REGION;
			m_BlurRegion = CreateRectRgn(0, 0, 0, 0);	// Create empty region
			int i = 1;

			do
			{
				ResizeBlur(blurRegion, RGN_OR);

				// Check for BlurRegion2, BlurRegion3, etc.
				_snwprintf_s(buffer, _TRUNCATE, USTR("BlurRegion%i"), ++i);
				blurRegion = reader.ReadString(buffer, USTR("")).c_str();
			}
			while (*blurRegion);
		}
		else
		{
			m_BlurMode = BLURMODE_FULL;
		}
	}
	else
	{
		m_BlurMode = BLURMODE_NONE;
	}

	// Load fonts in Resources folder
	bool hasResourceFonts = false;
	if (hasResourcesFolder)
	{
		WIN32_FIND_DATA fd = { 0 };
		UString resourceFontPath = m_ResourcesPath + USTR("Fonts\\*");

		HANDLE find = FindFirstFileEx(
			resourceFontPath.c_str(),
			FindExInfoBasic,
			&fd,
			FindExSearchNameMatch,
			nullptr,
			0);

		if (find != INVALID_HANDLE_VALUE)
		{
			m_FontCollection = m_Canvas.CreateFontCollection();

			do
			{
				if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
				{
					UString file(resourceFontPath, 0, resourceFontPath.length() - 1);
					file += fd.cFileName;
					if (m_FontCollection->AddFile(file.c_str()))
					{
						hasResourceFonts = true;
					}
					else
					{
						LogErrorF(this, USTR("Unable to load font: %s"), file.c_str());
					}
				}
			}
			while (FindNextFile(find, &fd));

			FindClose(find);
		}
	}

	// Load local fonts
	bool hasLocalFonts = false;
	const WCHAR* localFont = reader.ReadString<"LocalFont">(USTR("")).c_str();
	if (*localFont)
	{
		if (!m_FontCollection)
		{
			m_FontCollection = m_Canvas.CreateFontCollection();
		}

		int i = 1;
		do
		{
			// Try program folder first
			UString szFontFile = GetRainmeter().GetPath() + USTR("Fonts\\");
			szFontFile += localFont;
			if (!m_FontCollection->AddFile(szFontFile.c_str()))
			{
				szFontFile = localFont;
				MakePathAbsolute(szFontFile);
				if (m_FontCollection->AddFile(szFontFile.c_str()))
				{
					hasLocalFonts = true;
				}
				else
				{
					LogErrorF(this, USTR("Unable to load font: %s"), localFont);
				}
			}

			// Check for LocalFont2, LocalFont3, etc.
			_snwprintf_s(buffer, _TRUNCATE, USTR("LocalFont%i"), ++i);
			localFont = reader.ReadString(buffer, USTR("")).c_str();
		}
		while (*localFont);
	}

	// Log available non-installed fonts
	if ((hasResourceFonts || hasLocalFonts) && GetRainmeter().GetDebug())
	{
		auto fontCollection = m_FontCollection;
		if (fontCollection && fontCollection->InitializeCollection())
		{
			UString fontResourcePath = m_ResourcesPath + USTR("Fonts\\");
			UString fontSource = USTR("Source: ");
			if (hasLocalFonts) fontSource += USTR("LocalFont");
			if (hasResourceFonts)
			{
				if (hasLocalFonts) fontSource += USTR(", ");
				fontSource += USTR("@Resources=");
				fontSource += fontResourcePath;
			}

			UINT32 familyCount = 0;
			UString families;
			bool success = fontCollection->GetFontFamilies(familyCount, families);
			if (familyCount > 0 && !families.empty())
			{
				LogDebugF(this, USTR("Local Font families: Count=%i %s"), familyCount, fontSource.c_str());
				if (success)
				{
					LogDebugF(this, USTR("Local Font families: %s"), families.c_str());
				}
				else
				{
					LogErrorF(this, USTR("Local Font families: %s"), families.c_str());
				}
			}
		}
	}

	// Create all meters and measures. The meters and measures are not initialized in this loop
	// to avoid errors caused by referencing nonexistent [sections] in the options.
	m_HasNetMeasures = false;
	m_HasButtons = false;
	Meter* prevMeter = nullptr;
	for (auto iter = m_Parser.GetSectionNames().cbegin(); iter != m_Parser.GetSectionNames().cend(); ++iter)
	{
		const WCHAR* section = (*iter).c_str();
		if (_wcsicmp(USTR("Rainmeter"), section) != 0 &&
			_wcsicmp(USTR("Variables"), section) != 0 &&
			_wcsicmp(USTR("Metadata"), section) != 0)
		{
			const auto sectionID = IniNameRegistry::FindSection(section).value_or(IniSectionID{});
			auto sectionScope = m_Parser.GetOptionReader(section, sectionID);
			UString measureName = sectionScope.ReadString(USTR("Measure"), USTR(""), { .sectionVariables = false });
			if (!measureName.empty())
			{
				// In the past, Rainmeter included several default plugins. These plugins are now
				// included in Rainmeter.dll, but old skins referencing the old plugins. Here, we
				// attempt to translate:
				//   Measure=Plugin
				//   Plugin=Plugins\Foo.dll
				//
				// into:
				//   Measure=Foo
				if (_wcsicmp(measureName.c_str(), USTR("Plugin")) == 0)
				{
					const UStringView pluginPath = sectionScope.ReadString(USTR("Plugin"), USTR(""), { .sectionVariables = false });
					const UStringView pluginName = PathUtil::GetFileNameWithoutExtension(pluginPath);
					for (const auto oldDefaultPlugin : GetRainmeter().GetOldDefaultPlugins())
					{
						if (StringUtil::EqualsIgnoreCase(pluginName, oldDefaultPlugin))
						{
							// Equality comparison is OK since oldDefaultPlugin from a string literal as well.
							const WCHAR* adjustedName =
								oldDefaultPlugin == USTR("Drag&Drop") ? USTR("DragDrop") :
								oldDefaultPlugin == USTR("iTunesPlugin") ? USTR("iTunes") :
								oldDefaultPlugin == USTR("PingPlugin") ? USTR("Ping") :
								oldDefaultPlugin == USTR("PowerPlugin") ? USTR("Power") :
								oldDefaultPlugin == USTR("QuotePlugin") ? USTR("Quote") :
								oldDefaultPlugin == USTR("SpeedFanPlugin") ? USTR("SpeedFan") :
								oldDefaultPlugin == USTR("Win7AudioPlugin") ? USTR("Audio") :
								oldDefaultPlugin == USTR("WindowMessagePlugin") ? USTR("WindowMessage") :
								nullptr;
							if (adjustedName)
							{
								measureName = adjustedName;
							}
							else
							{
								measureName = pluginName;
							}
							break;
						}
					}
				}

				Measure* measure = Measure::Create(measureName.c_str(), this, section);
				if (measure)
				{
					m_Measures.push_back(measure);
					m_Parser.AddSection(measure);

					if (IsNetworkMeasure(measure))
					{
						m_HasNetMeasures = true;
						MeasureNet::UpdateIFTable();
					}
				}

				continue;
			}

			const UString& meterName = sectionScope.ReadString(USTR("Meter"), USTR(""), { .sectionVariables = false });
			if (!meterName.empty())
			{
				// It's a meter
				Meter* meter = Meter::Create(meterName.c_str(), this, section);
				if (meter)
				{
					m_Meters.push_back(meter);
					m_Parser.AddSection(meter);

					if (meter->GetTypeID() == TypeID<MeterButton>())
					{
						m_HasButtons = true;
					}
					else if (meter->GetTypeID() == TypeID<MeterTextEdit>())
					{
						m_HasInputMeters = true;
					}

					prevMeter = meter;
				}

				continue;
			}
		}
	}

	if (m_Meters.empty())
	{
		UString text = GetFormattedString(IDS_NoMetersInSkin, m_FolderPath.c_str(), m_FileName.c_str());
		GetRainmeter().ShowMessage(m_Window, text.c_str(), MB_OK | MB_ICONEXCLAMATION);
		return false;
	}

	// Setup each meter's relative meter used for positioning. This is done before
	// initialization since any "container" meter's may modify another meter's X/Y values.
	// First read the container option, then set the appropriate relative meter.
	for (Meter* meter : m_Meters)
	{
		auto reader = m_Parser.GetInheritableOptionReader(meter, true);
		meter->ReadContainerOptions(reader);
	}
	m_ResetRelativeMeters = true;
	UpdateRelativeMeters();

	// Read measure options. This is done before the meters to ensure that e.g. Substitute is used
	// when the meters get the value of the measure. The measures cannot be initialized yet as som
	// measures (e.g. Script) except that the meters are ready when calling Initialize().
	for (auto iter = m_Measures.cbegin(); iter != m_Measures.cend(); ++iter)
	{
		Measure* measure = *iter;
		measure->ReadOptions(m_Parser, false);
	}

	// Initialize meters.
	for (auto iter = m_Meters.cbegin(); iter != m_Meters.cend(); ++iter)
	{
		Meter* meter = *iter;
		meter->ReadOptions(m_Parser, true);
		meter->Initialize();
	}

	// Initialize measures.
	for (auto iter = m_Measures.cbegin(); iter != m_Measures.cend(); ++iter)
	{
		Measure* measure = *iter;
		measure->Initialize();
	}

	// Set window size temporarily
	for (auto iter = m_Meters.cbegin(); iter != m_Meters.cend(); ++iter)
	{
		bool bActiveTransition = true;  // Do not track the change of ActiveTransition
		UpdateMeter(*iter, bActiveTransition, true);
	}
	ResizeWindow(true);

	return true;
}

bool Skin::ResizeWindow(bool reset)
{
	int w = m_BackgroundMargins.left;
	int h = m_BackgroundMargins.top;

	// Get the largest meter point
	std::vector<Meter*>::const_iterator j = m_Meters.begin();
	for ( ; j != m_Meters.end(); ++j)
	{
		if ((*j)->IsContained()) continue;
		int mr = (*j)->GetX() + (*j)->GetW();
		w = std::max(w, mr);
		int mb = (*j)->GetY() + (*j)->GetH();
		h = std::max(h, mb);
	}

	w += m_BackgroundMargins.right;
	h += m_BackgroundMargins.bottom;

	w = std::max(w, (int)m_BackgroundSize.cx);
	h = std::max(h, (int)m_BackgroundSize.cy);

	if (!reset && m_WindowW == w && m_WindowH == h)
	{
		return false;		// The window is already correct size
	}

	// Reset size (this is calculated below)

	delete m_Background;
	m_Background = nullptr;

	if ((m_BackgroundMode == BGMODE_IMAGE || m_BackgroundMode == BGMODE_SCALED_IMAGE || m_BackgroundMode == BGMODE_TILED_IMAGE) && !m_BackgroundName.empty())
	{
		m_Background = new GeneralImage(USTR("Background"), nullptr, false, this);

		const auto rainmeterID = IniNameRegistry::InternSection<"Rainmeter">();
		auto reader = m_Parser.GetOptionReader(USTR("Rainmeter"), rainmeterID);
		m_Background->ReadOptions(m_Parser, reader);
		m_Background->LoadImage(m_BackgroundName);

		auto bitmap = m_Background->GetImage();

		if (!m_Background->IsLoaded())
		{
			m_BackgroundSize.cx = 0L;
			m_BackgroundSize.cy = 0L;

			m_WindowW = 0;
			m_WindowH = 0;
		}
		else
		{
			// Calculate the window dimensions
			m_BackgroundSize.cx = (LONG)bitmap->GetWidth();
			m_BackgroundSize.cy = (LONG)bitmap->GetHeight();

			if (m_BackgroundMode == BGMODE_IMAGE)
			{
				w = m_BackgroundSize.cx;
				h = m_BackgroundSize.cy;
			}
			else
			{
				w = std::max(w, (int)m_BackgroundSize.cx);
				h = std::max(h, (int)m_BackgroundSize.cy);
			}

			// Get the size form the background bitmap
			m_WindowW = w;
			m_WindowH = h;
			ComputePositionFromOptions();
		}
	}
	else
	{
		m_WindowW = w;
		m_WindowH = h;
		ComputePositionFromOptions();
	}

	if (m_SelectionOverlay) m_SelectionOverlay->Update();

	return true;
}

void Skin::Redraw()
{
	bool resized = false;
	if (m_ResizeWindow)
	{
		resized = ResizeWindow(m_ResizeWindow == RESIZEMODE_RESET);
		if (m_KeepOnScreen)
		{
			ClampPositionToScreenBounds(m_Position.GetSpace());
		}
		SetResizeWindowMode(RESIZEMODE_NONE);
	}

	if (IsSkinWindowInvisible(m_WindowOcclusionState))
	{
		m_HasPendingRedraw = true;
		if (resized)
		{
			UpdateWindowBounds(SWP_NOSENDCHANGING);
		}
		return;
	}

	m_HasPendingRedraw = false;
	m_Canvas.SetDpiScale(m_EffectiveScale);

	if (m_ToolTipsDirty)
	{
		for (Meter* meter : m_Meters)
		{
			meter->UpdateToolTip();
		}
		m_ToolTipsDirty = false;
	}

	// Create or clear the doublebuffer
	{
		int w = GetPhysicalWindowW();
		int h = GetPhysicalWindowH();
		if (w == 0 || h == 0)
		{
			// Set dummy size to avoid invalid state
			w = 1;
			h = 1;
		}

		if (w != m_Canvas.GetW() || h != m_Canvas.GetH())
		{
			if (!m_Canvas.Resize(w, h))
			{
				LogErrorF(this, USTR("Canvas resize failed (W=%d H=%d)"), w, h);
			}
		}
	}

	if (m_WindowW != 0 && m_WindowH != 0 && !PrepareContainerTextures()) return;

	if (!m_Canvas.BeginDraw())
	{
		return;
	}

	const bool selectionOverlayVisible = m_SelectionOverlay != nullptr;
	if (selectionOverlayVisible)
	{
		m_Canvas.Clear(Gfx::Color(Gfx::Color::Black, 0.1f));
		m_Canvas.PushOpacityLayer(0.9f);
	}
	else
	{
		m_Canvas.Clear();
	}

	if (m_WindowW != 0 && m_WindowH != 0)
	{
		if (m_Background)
		{
			const auto bitmap = m_Background->GetImage();
			if (bitmap == nullptr)
			{
				if (selectionOverlayVisible) m_Canvas.PopLayer();
				m_Canvas.EndDraw();
				return;
			}

			if (m_BackgroundMode == BGMODE_IMAGE)
			{
				const Gfx::Rect dst = Gfx::Rect(0.0f, 0.0f, (FLOAT)m_WindowW, (FLOAT)m_WindowH);
				const Gfx::Rect src = Gfx::Rect(0.0f, 0.0f, (FLOAT)bitmap->GetWidth(), (FLOAT)bitmap->GetHeight());
				m_Canvas.DrawBitmap(bitmap, dst, src);
			}
			else if (m_BackgroundMode == BGMODE_SCALED_IMAGE)
			{
				const RECT m = m_BackgroundMargins;

				const FLOAT dstX0 = m_Canvas.SnapToPixel(0.0f);
				const FLOAT dstX1 = m_Canvas.SnapToPixel((FLOAT)m.left);
				const FLOAT dstX2 = m_Canvas.SnapToPixel((FLOAT)(m_WindowW - m.right));
				const FLOAT dstX3 = m_Canvas.SnapToPixel((FLOAT)m_WindowW);
				const FLOAT dstY0 = m_Canvas.SnapToPixel(0.0f);
				const FLOAT dstY1 = m_Canvas.SnapToPixel((FLOAT)m.top);
				const FLOAT dstY2 = m_Canvas.SnapToPixel((FLOAT)(m_WindowH - m.bottom));
				const FLOAT dstY3 = m_Canvas.SnapToPixel((FLOAT)m_WindowH);

				const FLOAT srcX0 = 0.0f;
				const FLOAT srcX1 = (FLOAT)m.left;
				const FLOAT srcX2 = (FLOAT)(m_BackgroundSize.cx - m.right);
				const FLOAT srcX3 = (FLOAT)m_BackgroundSize.cx;
				const FLOAT srcY0 = 0.0f;
				const FLOAT srcY1 = (FLOAT)m.top;
				const FLOAT srcY2 = (FLOAT)(m_BackgroundSize.cy - m.bottom);
				const FLOAT srcY3 = (FLOAT)m_BackgroundSize.cy;

				if (m.top > 0L)
				{
					if (m.left > 0L) m_Canvas.DrawBitmap(bitmap, { dstX0, dstY0, dstX1, dstY1 }, { srcX0, srcY0, srcX1, srcY1 });
					m_Canvas.DrawBitmap(bitmap, { dstX1, dstY0, dstX2, dstY1 }, { srcX1, srcY0, srcX2, srcY1 });
					if (m.right > 0L) m_Canvas.DrawBitmap(bitmap, { dstX2, dstY0, dstX3, dstY1 }, { srcX2, srcY0, srcX3, srcY1 });
				}

				if (m.left > 0L) m_Canvas.DrawBitmap(bitmap, { dstX0, dstY1, dstX1, dstY2 }, { srcX0, srcY1, srcX1, srcY2 });
				m_Canvas.DrawBitmap(bitmap, { dstX1, dstY1, dstX2, dstY2 }, { srcX1, srcY1, srcX2, srcY2 });
				if (m.right > 0L) m_Canvas.DrawBitmap(bitmap, { dstX2, dstY1, dstX3, dstY2 }, { srcX2, srcY1, srcX3, srcY2 });

				if (m.bottom > 0L)
				{
					if (m.left > 0L) m_Canvas.DrawBitmap(bitmap, { dstX0, dstY2, dstX1, dstY3 }, { srcX0, srcY2, srcX1, srcY3 });
					m_Canvas.DrawBitmap(bitmap, { dstX1, dstY2, dstX2, dstY3 }, { srcX1, srcY2, srcX2, srcY3 });
					if (m.right > 0L) m_Canvas.DrawBitmap(bitmap, { dstX2, dstY2, dstX3, dstY3 }, { srcX2, srcY2, srcX3, srcY3 });
				}
			}
			else if (m_BackgroundMode == BGMODE_TILED_IMAGE)
			{
				const Gfx::Rect dst = Gfx::Rect(0.0f, 0.0f, (FLOAT)m_WindowW, (FLOAT)m_WindowH);
				const Gfx::Rect src = Gfx::Rect(0.0f, 0.0f, (FLOAT)bitmap->GetWidth(), (FLOAT)bitmap->GetHeight());
				m_Canvas.DrawTiledBitmap(bitmap, dst, src);
			}
		}
		else if (m_BackgroundMode == BGMODE_SOLID)
		{
			// Draw the solid color background
			Gfx::Rect r = Gfx::Rect(0.0f, 0.0f, (FLOAT)m_WindowW, (FLOAT)m_WindowH);

			if (m_SolidColor.a != 0.0f || m_SolidColor2.a != 0.0f)
			{
				if (m_SolidColor.r == m_SolidColor2.r && m_SolidColor.g == m_SolidColor2.g &&
					m_SolidColor.b == m_SolidColor2.b && m_SolidColor.a == m_SolidColor2.a)
				{
					m_Canvas.Clear(m_SolidColor);
				}
				else
				{
					m_Canvas.FillGradientRectangle(r, m_SolidColor, m_SolidColor2, m_SolidAngle);
				}
			}

			if (m_SolidBevel != BEVELTYPE_NONE)
			{
				Gfx::Color lightColor = m_BevelColor;
				Gfx::Color darkColor = m_BevelColor2;

				if (m_SolidBevel == BEVELTYPE_DOWN)
				{
					std::swap(lightColor, darkColor);
				}

				Meter::DrawBevel(m_Canvas, r, lightColor, darkColor, false);
			}
		}

		// Draw the meters
		for (auto meter : m_Meters)
		{
			if (DrawContainer(meter)) continue;

			const auto& matrix = meter->GetTransformationMatrix();
			if (!matrix.IsIdentity())
			{
				m_Canvas.SetTransform(matrix);
				meter->Draw(m_Canvas);
				m_Canvas.ResetTransform();
			}
			else
			{
				meter->Draw(m_Canvas);
			}
		}
	}

	m_Canvas.ResetTransform();
	if (selectionOverlayVisible)
	{
		m_Canvas.PopLayer();
	}

	UpdateWindowContents();
	m_Canvas.EndDraw();
}

void Skin::UpdateWindowContents()
{
	BLENDFUNCTION blendPixelFunction = { AC_SRC_OVER, 0, (BYTE)m_TransparencyValue, AC_SRC_ALPHA };
	POINT ptWindowScreenPosition = GetPositionAsPhysical();
	POINT ptSrc = { 0 };
	SIZE szWindow = { m_Canvas.GetW(), m_Canvas.GetH() };

	HDC dcMemory = m_Canvas.GetDC();
	if (!dcMemory) return;

	if (!UpdateLayeredWindow(m_Window, nullptr, &ptWindowScreenPosition, &szWindow, dcMemory, &ptSrc, 0, &blendPixelFunction, ULW_ALPHA))
	{
		// Retry after resetting WS_EX_LAYERED flag.
		RemoveWindowExStyle(WS_EX_LAYERED);
		AddWindowExStyle(WS_EX_LAYERED);
		UpdateLayeredWindow(m_Window, nullptr, &ptWindowScreenPosition, &szWindow, dcMemory, &ptSrc, 0, &blendPixelFunction, ULW_ALPHA);
	}

	m_Canvas.ReleaseDC();
}

void Skin::UpdateWindowTransparency(int alpha)
{
	const bool changed = m_TransparencyValue != alpha;
	m_TransparencyValue = alpha;

	BLENDFUNCTION blendPixelFunction = { AC_SRC_OVER, 0, (BYTE)m_TransparencyValue, AC_SRC_ALPHA };
	UpdateLayeredWindow(m_Window, nullptr, nullptr, nullptr, nullptr, nullptr, 0, &blendPixelFunction, ULW_ALPHA);

	if (changed)
	{
		MeasurePlugin::HandleSkinSettingChange(this, RmSkinSettingChange::Transparency);
	}
}

bool Skin::PrepareContainerTextures()
{
	const bool antiAlias = m_Canvas.GetAntiAliasing();
	bool drawing = false;
	for (auto container : m_Meters)
	{
		if (container->IsContained() || !container->IsContainer()) continue;
		if (container->GetW() <= 0 || container->GetH() <= 0) continue;

		if (!drawing)
		{
			if (!m_Canvas.BeginDraw()) return false;
			drawing = true;
		}

		container->ResizeContainerTextures();
		auto content = container->GetContainerContentTexture();
		auto mask = container->GetContainerTexture();
		if (!mask->GetBitmap()->HasDeviceResources() || !m_Canvas.SetTarget(content)) continue;

		m_Canvas.Clear();
		const auto offset = Gfx::Transform::Translation(-(FLOAT)container->GetX(), -(FLOAT)container->GetY());
		for (auto item : container->GetContainerItems())
		{
			m_Canvas.SetTransform(item->GetTransformationMatrix() * offset);
			item->Draw(m_Canvas);
		}
		m_Canvas.ResetTransform();

		m_Canvas.SetTarget(mask);
		m_Canvas.Clear();
		m_Canvas.SetTransform(container->GetTransformationMatrix() * offset);
		container->Draw(m_Canvas);
		m_Canvas.ResetTransform();
	}

	if (!drawing) return true;

	m_Canvas.ResetTarget();
	m_Canvas.SetAntiAliasing(antiAlias);

	// Finish drawing all container textures before the main pass reads them.
	return m_Canvas.EndDraw();
}

bool Skin::DrawContainer(Meter* container)
{
	if (container->IsContained()) return true;
	if (!container->IsContainer()) return false;
	if (container->GetW() <= 0 || container->GetH() <= 0) return true;

	auto content = container->GetContainerContentTexture();
	auto mask = container->GetContainerTexture();
	const auto position = Gfx::Point((FLOAT)container->GetX(), (FLOAT)container->GetY());
	m_Canvas.DrawMaskedTexture(*content, *mask, position);
	return true;
}

void Skin::UpdateRelativeMeters()
{
	if (!m_ResetRelativeMeters) return;

	ankerl::unordered_dense::map<Meter*, Meter*> containers;
	Meter* previousMeter = nullptr;

	for (auto* meter : m_Meters)
	{
		if (meter->IsContained())
		{
			// Contained meters can only be relative to other meters contained
			// in the same container, or to the container itself.
			Meter* container = meter->GetContainerMeter();
			auto item = containers.find(container);
			if (item != containers.end())
			{
				meter->SetRelativeMeter(item->second);
			}
			else
			{
				meter->SetRelativeMeter(container);
			}

			containers[container] = meter;
			continue;
		}

		if (meter->IsContainer())
		{
			// Container meters can only be relative to other non-contained meters
			containers[meter] = meter;
		}

		meter->SetRelativeMeter(previousMeter);
		previousMeter = meter;
	}

	m_ResetRelativeMeters = false;
}

void Skin::PostUpdate(bool bActiveTransition)
{
	// Image updates can release bitmaps even when the skin skips drawing.
	Gfx::Canvas::FlushResources();

	// Start/stop the transition timer if necessary
	if (bActiveTransition && !m_ActiveTransition)
	{
		SetTimer(m_Window, TIMER_TRANSITION, m_TransitionUpdate, nullptr);
		m_ActiveTransition = true;
	}
	else if (m_ActiveTransition && !bActiveTransition)
	{
		KillTimer(m_Window, TIMER_TRANSITION);
		m_ActiveTransition = false;
	}
}

bool Skin::UpdateMeasure(Measure* measure, bool force)
{
	bool bUpdate = false;

	if (force)
	{
		measure->ResetUpdateCounter();
	}

	int updateDivider = measure->GetUpdateDivider();
	if (updateDivider >= 0 || force)
	{
		const bool rereadOptions = measure->HasDynamicVariables() && (measure->GetUpdateCounter() + 1) >= updateDivider;
		bUpdate = measure->Update(rereadOptions);
	}

	return bUpdate;
}

bool Skin::UpdateMeter(Meter* meter, bool& bActiveTransition, bool force)
{
	bool bUpdate = false;

	if (force)
	{
		meter->ResetUpdateCounter();
	}

	int updateDivider = meter->GetUpdateDivider();
	if (updateDivider >= 0 || force)
	{
		if (meter->HasDynamicVariables() &&
			(meter->GetUpdateCounter() + 1) >= updateDivider)
		{
			meter->ReadOptions(m_Parser, true);
		}

		bUpdate = meter->Update();
	}

	meter->UpdateToolTip();
	meter->ResizeContainerTextures();

	// Check for transitions
	if (!bActiveTransition && meter->HasActiveTransition())
	{
		bActiveTransition = true;
	}

	return bUpdate;
}

void Skin::Update(UpdateOptions options)
{
	if (!options.refresh && !options.force && m_InvisibleUpdate >= 0 && IsSkinWindowInvisible(m_WindowOcclusionState) &&
		(m_InvisibleUpdate == 0 || (GetTickCount64() - m_LastUpdateTime) < (ULONGLONG)m_InvisibleUpdate))
	{
		++m_SkippedUpdateCount;
		return;
	}

	if (m_SkippedUpdateCount > 0)
	{
		// Account for the skipped updates so that sections with an update divider are
		// updated as if the skin had been updating all along.
		for (auto& measure : m_Measures) measure->AdvanceUpdateCounter(m_SkippedUpdateCount);
		for (auto& meter : m_Meters) meter->AdvanceUpdateCounter(m_SkippedUpdateCount);
		m_SkippedUpdateCount = 0;
	}

	if (m_InvisibleUpdate > 0) m_LastUpdateTime = GetTickCount64();

	++m_UpdateCounter;

	if (!m_Measures.empty())
	{
		// Pre-updates
		if (m_HasNetMeasures)
		{
			MeasureNet::UpdateIFTable();
			MeasureNet::UpdateStats();
		}

		// Update all measures
		std::vector<Measure*>::const_iterator i = m_Measures.begin();
		for ( ; i != m_Measures.end(); ++i)
		{
			if (UpdateMeasure((*i), options.refresh))
			{
				(*i)->DoUpdateAction();
				(*i)->DoChangeAction();
			}
		}
	}

	DialogDebug::UpdateMeasures(this);

	// Update all meters
	bool bActiveTransition = false;
	bool bUpdate = false;
	std::vector<Meter*>::const_iterator j = m_Meters.begin();
	for ( ; j != m_Meters.end(); ++j)
	{
		if (UpdateMeter((*j), bActiveTransition, options.refresh))
		{
			bUpdate = true;

			(*j)->DoUpdateAction();
		}
	}

	UpdateRelativeMeters();

	// Redraw all meters
	if (bUpdate || m_ResizeWindow || options.refresh)
	{
		if (m_DynamicWindowSize)
		{
			// Resize the window
			SetResizeWindowMode(RESIZEMODE_CHECK);
		}

		// If our option is to disable when in an RDP session, then check if in an RDP session.
		// Only redraw if we are not in a remote session
		if (GetRainmeter().IsRedrawable())
		{
			Redraw();
		}
	}

	// Post-updates
	PostUpdate(bActiveTransition);

	if (!m_OnUpdateAction.empty())
	{
		GetRainmeter().ExecuteCommand(m_OnUpdateAction.c_str(), this);
	}
}

// Returns whether the skin still needs to be polled on the next tick.
bool Skin::UpdateMouseState()
{
	if (m_State != STATE_RUNNING) return false;
	if (m_Dragging) return true;

	const bool inside = ShowWindowIfAppropriate();

	if (m_WindowZPosition == ZPOSITION_ONTOPMOST)
	{
		ChangeZPos(ZPOSITION_ONTOPMOST);
	}

	if (m_MouseOver)
	{
		POINT pos = System::GetCursorPosition();
		if (!m_ClickThrough)
		{
			if (WindowFromPoint(pos) == m_Window)
			{
				SetMouseLeaveEvent(false);
			}
			else
			{
				OnMouseLeave(m_WindowDraggable ? WM_NCMOUSELEAVE : WM_MOUSELEAVE, 0, 0);
			}
		}
		else
		{
			bool keyDown = IsCtrlKeyDown() || IsShiftKeyDown() || IsAltKeyDown();
			if (!keyDown || GetWindowFromPoint(pos) != m_Window)
			{
				OnMouseLeave(m_WindowDraggable ? WM_NCMOUSELEAVE : WM_MOUSELEAVE, 0, 0);
			}
		}
	}

	return inside || m_MouseOver || m_ActiveFade || m_WindowZPosition == ZPOSITION_ONTOPMOST;
}

// Handles the timers. The METERTIMER updates all the measures
LRESULT Skin::OnTimer(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (wParam)
	{
	case TIMER_METER:
		Update();
		break;

	case TIMER_CARET:
		// Redraw only on the ticks where the caret actually blinked to the other phase, since a
		// redraw repaints the whole skin.
		if (m_InputFocusMeter && m_InputFocusMeter->NeedsCaretRedraw())
		{
			Redraw();
		}
		break;

	case TIMER_TRANSITION:
		{
			// Redraw only if there is active transition still going
			bool bActiveTransition = false;
			std::vector<Meter*>::const_iterator j = m_Meters.begin();
			for ( ; j != m_Meters.end(); ++j)
			{
				if ((*j)->HasActiveTransition())
				{
					bActiveTransition = true;
					break;
				}
			}

			if (bActiveTransition)
			{
				Redraw();
			}
			else
			{
				// Stop the transition timer
				KillTimer(m_Window, TIMER_TRANSITION);
				m_ActiveTransition = false;
			}
		}
		break;

	case TIMER_FADE:
		{
			// We kill the timer below after completing the fade, but there might have still been
			// TIMER_FADE messages queued up. Ignore those messages.
			if (!m_ActiveFade)
			{
				break;
			}

			ULONGLONG ticks = GetTickCount64();
			if (m_FadeStartTime == 0)
			{
				m_FadeStartTime = ticks;
			}

			if (ticks - m_FadeStartTime > (ULONGLONG)m_FadeDuration)
			{
				m_ActiveFade = false;
				KillTimer(m_Window, TIMER_FADE);
				m_FadeStartTime = 0;
				if (m_FadeEndValue == 0)
				{
					ShowWindow(m_Window, SW_HIDE);
				}
				else
				{
					UpdateWindowTransparency(m_FadeEndValue);
				}
			}
			else
			{
				double value = (double)(__int64)(ticks - m_FadeStartTime);
				value /= (double)m_FadeDuration;
				value *= (double)(m_FadeEndValue - m_FadeStartValue);
				value += (double)m_FadeStartValue;
				value = std::min(value, 255.0);
				value = std::max(value, 0.0);

				UpdateWindowTransparency((int)value);
			}
		}
		break;

	case TIMER_DEACTIVATE:
		// A nested popup menu can pump this timer before OnRefreshAction returns.
		// Leave the timer running so this skin is deleted on a later tick.
		if (m_FadeStartTime == 0 && !m_InRefreshAction)
		{
			KillTimer(m_Window, TIMER_DEACTIVATE);
			GetRainmeter().RemoveUnmanagedSkin(this);
			delete this;
		}
		break;

	default:
		{
			auto it = m_DelayedCommands.find(wParam);
			if (it != m_DelayedCommands.end())
			{
				KillTimer(m_Window, wParam);
				GetRainmeter().ExecuteCommand(it->second.c_str(), this, true);
				m_DelayedCommands.erase(it);
			}
		}
	}

	return 0;
}

void Skin::FadeWindow(int from, int to)
{
	UpdateFadeDuration();

	if (m_FadeDuration == 0)
	{
		if (to == 0)
		{
			ShowWindow(m_Window, SW_HIDE);
		}
		else
		{
			if (m_FadeDuration == 0)
			{
				UpdateWindowTransparency(to);
			}
			if (from == 0)
			{
				if (!m_Hidden)
				{
					ShowWindow(m_Window, SW_SHOWNOACTIVATE);
				}
			}
		}
	}
	else
	{
		m_FadeStartTime = 0;
		m_FadeStartValue = from;
		m_FadeEndValue = to;
		UpdateWindowTransparency(from);
		if (from == 0)
		{
			if (!m_Hidden)
			{
				ShowWindow(m_Window, SW_SHOWNOACTIVATE);
			}
		}

		m_ActiveFade = true;
		SetTimer(m_Window, TIMER_FADE, INTERVAL_FADE, nullptr);
	}
}

void Skin::HideFade()
{
	m_Hidden = true;
	if (IsWindowVisible(m_Window))
	{
		FadeWindow(m_AlphaValue, 0);
	}
}

void Skin::ShowFade()
{
	m_Hidden = false;
	if (!IsWindowVisible(m_Window))
	{
		FadeWindow(0, (m_WindowHide == HIDEMODE_FADEOUT) ? 255 : m_AlphaValue);
	}
}

// Returns whether the cursor is over the skin.
bool Skin::ShowWindowIfAppropriate()
{
	bool keyDown = IsCtrlKeyDown() || IsShiftKeyDown() || IsAltKeyDown();

	POINT pos = System::GetCursorPosition();
	POINT posScr = pos;

	MapWindowPoints(nullptr, m_Window, &pos, 1);
	bool inside = HitTestDevice(pos.x, pos.y);

	if (inside)
	{
		inside = (GetWindowFromPoint(posScr) == m_Window);
	}

	if (m_ClickThrough)
	{
		if (!inside || keyDown)
		{
			// If Alt, shift or control is down, remove the transparent flag
			RemoveWindowExStyle(WS_EX_TRANSPARENT);
		}
	}

	if (m_WindowHide)
	{
		if (!m_Hidden && !inside && !keyDown)
		{
			switch (m_WindowHide)
			{
			case HIDEMODE_HIDE:
				if (m_TransparencyValue == 0 || !IsWindowVisible(m_Window))
				{
					ShowWindow(m_Window, SW_SHOWNOACTIVATE);
					FadeWindow(0, m_AlphaValue);
				}
				break;

			case HIDEMODE_FADEIN:
				if (m_AlphaValue != 255 && m_TransparencyValue == 255)
				{
					FadeWindow(255, m_AlphaValue);
				}
				break;

			case HIDEMODE_FADEOUT:
				if (m_AlphaValue != 255 && m_TransparencyValue == m_AlphaValue)
				{
					FadeWindow(m_AlphaValue, 255);
				}
				break;
			}
		}
	}
	else
	{
		if (!m_Hidden)
		{
			if (m_TransparencyValue == 0 || !IsWindowVisible(m_Window))
			{
				ShowWindow(m_Window, SW_SHOWNOACTIVATE);
				FadeWindow(0, m_AlphaValue);
			}
		}
	}

	return inside;
}

HWND Skin::GetWindowFromPoint(POINT pos)
{
	HWND hwndPos = WindowFromPoint(pos);

	if (hwndPos == m_Window || (!m_ClickThrough && m_WindowHide != HIDEMODE_HIDE))
	{
		return hwndPos;
	}

	MapWindowPoints(nullptr, m_Window, &pos, 1);

	if (HitTestDevice(pos.x, pos.y))
	{
		if (hwndPos)
		{
			HWND hWnd = GetAncestor(hwndPos, GA_ROOT);
			while (hWnd = FindWindowEx(nullptr, hWnd, METERWINDOW_CLASS_NAME, nullptr))
			{
				if (hWnd == m_Window)
				{
					return hwndPos;
				}
			}
		}
		return m_Window;
	}

	return hwndPos;
}

bool Skin::HitTest(int x, int y)
{
	const POINT pos = {
		(int)floorf((float)x * m_EffectiveScale),
		(int)floorf((float)y * m_EffectiveScale)
	};
	return HitTestDevice(pos.x, pos.y);
}

bool Skin::HitTestDevice(int x, int y)
{
	return m_Canvas.IsTransparentPixel(x, y);
}

void Skin::HandleButtons(POINT pos, BUTTONPROC proc, bool execute)
{
	bool redraw = false;
	HCURSOR cursor = nullptr;

	std::vector<Meter*>::const_reverse_iterator j = m_Meters.rbegin();
	for ( ; j != m_Meters.rend(); ++j)
	{
		// Hidden meters are ignored
		if ((*j)->IsHidden()) continue;

		MeterButton* button = nullptr;
		if (m_HasButtons && (*j)->GetTypeID() == TypeID<MeterButton>())
		{
			button = (MeterButton*)(*j);
			if (button)
			{
				switch (proc)
				{
				case BUTTONPROC_DOWN:
					redraw |= button->MouseDown(pos);
					break;

				case BUTTONPROC_UP:
					redraw |= button->MouseUp(pos, execute);
					break;

				case BUTTONPROC_MOVE:
				default:
					redraw |= button->MouseMove(pos);
					break;
				}
			}
		}

		// Get cursor if required
		if (!cursor && (*j)->GetMouse().GetCursorState())
		{
			if ((*j)->HasMouseAction())
			{
				if ((*j)->HitTest(pos.x, pos.y))
				{
					cursor = (*j)->GetMouse().GetCursor();
				}
			}
			else
			{
				// Special case for Button meter: reacts only on valid pixel in button image
				if (button && button->HitTest2(pos.x, pos.y))
				{
					cursor = (*j)->GetMouse().GetCursor(true);
				}
			}
		}
	}

	if (redraw)
	{
		Redraw();
	}

	if (!cursor && GetInputMeterAt(pos.x, pos.y, MOUSE_LMB_UP))
	{
		cursor = LoadCursor(nullptr, IDC_IBEAM);
	}

	if (!cursor)
	{
		cursor = LoadCursor(nullptr, IDC_ARROW);
	}

	SetCursor(cursor);
}

LRESULT Skin::OnSetCursor(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// Do nothing without calling DefWindowProc.
	return 0;
}

LRESULT Skin::OnEnterMenuLoop(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// Set cursor to default
	SetCursor(LoadCursor(nullptr, IDC_ARROW));

	return 0;
}

LRESULT Skin::OnMouseMove(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// Any mouse contact with the skin may need follow-up polling: to detect the leave, to restore
	// a window hidden by OnHover, or to drop the transparent flag when a modifier key is held.
	System::StartMouseTimer();

	// A selection drag owns the mouse until the button comes back up. Checked before anything else
	// so that dragging out of the window extends the selection instead of hiding the skin. Only
	// WM_MOUSEMOVE carries the key flags in wParam; WM_NCMOUSEMOVE puts a hit-test code there.
	if (m_InputDragging && uMsg == WM_MOUSEMOVE)
	{
		if ((wParam & MK_LBUTTON) == 0)
		{
			// The button came up somewhere we never saw, e.g. over another window.
			EndInputDrag();
		}
		else if (m_InputFocusMeter)
		{
			const auto pos = GetMouseMessageSkinPosition(uMsg, lParam);
			if (m_InputFocusMeter->SetCaretFromPoint(pos.x, pos.y, true))
			{
				Redraw();
			}

			return 0;
		}
	}

	bool keyDown = IsCtrlKeyDown() || IsShiftKeyDown() || IsAltKeyDown();

	if (!keyDown)
	{
		if (m_ClickThrough)
		{
			AddWindowExStyle(WS_EX_TRANSPARENT);
		}

		if (!m_Hidden)
		{
			// If Alt, shift or control is down, do not hide the window
			switch (m_WindowHide)
			{
			case HIDEMODE_HIDE:
				if (m_TransparencyValue == m_AlphaValue)
				{
					FadeWindow(m_AlphaValue, 0);
				}
				break;

			case HIDEMODE_FADEIN:
				if (m_AlphaValue != 255 && m_TransparencyValue == m_AlphaValue)
				{
					FadeWindow(m_AlphaValue, 255);
				}
				break;

			case HIDEMODE_FADEOUT:
				if (m_AlphaValue != 255 && m_TransparencyValue == 255)
				{
					FadeWindow(255, m_AlphaValue);
				}
				break;
			}
		}
	}

	// If the skin is selected, do not process any mouse 'move' actions
	if (IsSelected()) return 0;

	if (!m_ClickThrough || keyDown || m_MouseMeasureCapture)
	{
		++m_MouseMoveCounter;

		const auto pos = GetMouseMessageSkinPosition(uMsg, lParam);

		while (DoMoveAction(pos.x, pos.y, MOUSE_LEAVE)) ;
		while (DoMoveAction(pos.x, pos.y, MOUSE_OVER)) ;

		HandleButtons(pos, BUTTONPROC_MOVE);
	}

	return 0;
}

LRESULT Skin::OnMouseLeave(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// If the skin is selected, do not process any mouse 'leave' actions
	if (IsSelected()) return 0;

	POINT pos = System::GetCursorPosition();
	HWND hWnd = WindowFromPoint(pos);
	if (!hWnd || (hWnd != m_Window && GetParent(hWnd) != m_Window))  // ignore tooltips
	{
		++m_MouseMoveCounter;

		POINT pos = { SHRT_MIN, SHRT_MIN };
		while (DoMoveAction(pos.x, pos.y, MOUSE_LEAVE)) ;  // Leave all forcibly

		HandleButtons(pos, BUTTONPROC_MOVE);
	}

	return 0;
}

LRESULT Skin::OnMouseScrollMove(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// If the skin is selected, do not process mouse 'scroll' actions
	if (IsSelected()) return 0;

	const auto forwardedFromInputMessage = uMsg == WM_INPUT;
	uMsg = WM_MOUSEWHEEL;

	// Fix for Notepad++, which sends WM_MOUSEWHEEL to unfocused windows.
	if (!forwardedFromInputMessage && m_Window != GetFocus()) return 0;

	const auto pos = GetMouseMessageSkinPosition(uMsg, lParam);
	HandleButtons(pos, BUTTONPROC_MOVE);

	const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
	const MOUSEACTION action = (delta < 0) ? MOUSE_MW_DOWN : MOUSE_MW_UP;
	DoAction(pos.x, pos.y, action, false);

	return 0;
}

LRESULT Skin::OnMouseHScrollMove(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// If the skin is selected, do not process mouse 'horizontal scroll' actions
	if (IsSelected()) return 0;

	const auto pos = GetMouseMessageSkinPosition(uMsg, lParam);
	HandleButtons(pos, BUTTONPROC_MOVE);

	const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
	const MOUSEACTION action = (delta < 0) ? MOUSE_MW_LEFT : MOUSE_MW_RIGHT;
	DoAction(pos.x, pos.y, action, false);

	return 0;
}

LRESULT Skin::OnCommand(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// If the menu item was previously checked, lParam will be 1.
	const bool enable = lParam == 0;

	switch (wParam)
	{
	case IDM_SKIN_EDITSKIN:
		GetRainmeter().EditSkinFile(m_FolderPath, m_FileName);
		break;

	case IDM_SKIN_REFRESH:
		Refresh(false);
		break;

	case IDM_SKIN_FOCUS:
		ChangeSingleZPos(m_WindowZPosition, { .activate = true });
		break;

	case IDM_SKIN_OPENSKINSFOLDER:
		GetRainmeter().OpenSkinFolder(m_FolderPath);
		break;

	case IDM_SKIN_MANAGESKIN:
		DialogManage::OpenSkin(this);
		break;

	case IDM_SKIN_DEBUGSKIN:
		DialogDebug::OpenSkin(this);
		break;

	case IDM_SKIN_VERYTOPMOST:
		SetWindowZPosition(ZPOSITION_ONTOPMOST);
		break;

	case IDM_SKIN_TOPMOST:
		SetWindowZPosition(ZPOSITION_ONTOP);
		break;

	case IDM_SKIN_BOTTOM:
		SetWindowZPosition(ZPOSITION_ONBOTTOM);
		break;

	case IDM_SKIN_NORMAL:
		SetWindowZPosition(ZPOSITION_NORMAL);
		break;

	case IDM_SKIN_ONDESKTOP:
		SetWindowZPosition(ZPOSITION_ONDESKTOP);
		break;

	case IDM_SKIN_KEEPONSCREEN:
		if (IsSelected())
		{
			m_OldKeepOnScreen = enable;
		}
		else
		{
			SetKeepOnScreen(enable);
		}
		SetKeepOnScreen(enable);
		break;

	case IDM_SKIN_FAVORITE:
		SetFavorite(enable);
		break;

	case IDM_SKIN_CLICKTHROUGH:
		if (IsSelected())
		{
			m_OldClickThrough = enable;
		}
		else
		{
			SetClickThrough(enable);
		}
		break;

	case IDM_SKIN_DRAGGABLE:
		if (IsSelected())
		{
			m_OldWindowDraggable = enable;
		}
		else
		{
			SetWindowDraggable(enable);
		}
		break;

	case IDM_SKIN_HIDEONMOUSE_NONE:
		if (m_WindowHide != HIDEMODE_NONE)
		{
			SetWindowHide(HIDEMODE_NONE);
		}
		break;

	case IDM_SKIN_HIDEONMOUSE:
		if (m_WindowHide != HIDEMODE_HIDE)
		{
			SetWindowHide(HIDEMODE_HIDE);
		}
		break;

	case IDM_SKIN_TRANSPARENCY_FADEIN:
		if (m_WindowHide != HIDEMODE_FADEIN)
		{
			SetWindowHide(HIDEMODE_FADEIN);
		}
		break;

	case IDM_SKIN_TRANSPARENCY_FADEOUT:
		if (m_WindowHide != HIDEMODE_FADEOUT)
		{
			SetWindowHide(HIDEMODE_FADEOUT);
		}
		break;

	case IDM_SKIN_REMEMBERPOSITION:
		SetSavePosition(enable);
		break;

	case IDM_SKIN_SNAPTOEDGES:
		SetSnapEdges(enable);
		break;

	case IDM_CLOSESKIN:
		if (m_State != STATE_CLOSING)
		{
			GetRainmeter().DeactivateSkin(this, -1);
		}
		break;

	case IDM_SKIN_SELECT:
		Select();
		break;

	case IDM_SKIN_FROMRIGHT:
		m_Position.GetX().SetFromOpposite(enable);
		SavePositionIfAppropriate();
		break;

	case IDM_SKIN_FROMBOTTOM:
		m_Position.GetY().SetFromOpposite(enable);
		SavePositionIfAppropriate();
		break;

	case IDM_SKIN_XPERCENTAGE:
		m_Position.GetX().SetPercentage(enable);
		SavePositionIfAppropriate();
		break;

	case IDM_SKIN_YPERCENTAGE:
		m_Position.GetY().SetPercentage(enable);
		SavePositionIfAppropriate();
		break;

	case IDM_SKIN_MONITOR_AUTOSELECT:
		SetAutoSelectScreen(enable);
		break;

	default:
		if (wParam >= IDM_SKIN_TRANSPARENCY_0 && wParam <= IDM_SKIN_TRANSPARENCY_100)
		{
			if (wParam == IDM_SKIN_TRANSPARENCY_100)
			{
				m_AlphaValue = 1;
			}
			else
			{
				m_AlphaValue = (int)(255.0 - (wParam - IDM_SKIN_TRANSPARENCY_0) * (230.0 / (IDM_SKIN_TRANSPARENCY_90 - IDM_SKIN_TRANSPARENCY_0)));
			}

			UpdateWindowTransparency(m_AlphaValue);
			WriteOptions(OPTION_ALPHAVALUE);
		}
		else if (wParam >= IDM_SKIN_ZOOM_80 && wParam <= IDM_SKIN_ZOOM_150)
		{
			static const int c_Zooms[] = { 80, 90, 100, 110, 120, 130, 140, 150 };
			SetZoom(c_Zooms[wParam - IDM_SKIN_ZOOM_80]);
		}
		else if (wParam == IDM_SKIN_ZOOM_DEFAULT)
		{
			ClearZoom();
		}
		else if (wParam == IDM_SKIN_ZOOM_CUSTOM)
		{
			// Current custom zoom value. Nothing to change.
		}
		else if (wParam == IDM_SKIN_MONITOR_PRIMARY || wParam >= ID_MONITOR_FIRST && wParam <= ID_MONITOR_LAST)
		{
			const auto& monitorsInfo = MonitorUtil::GetMultiMonitorInfo();
			const std::vector<MonitorInfo>& monitors = monitorsInfo.monitors;

			int monitor = 0;
			bool monitorDefined = false;
			if (wParam == IDM_SKIN_MONITOR_PRIMARY)
			{
				monitor = monitorsInfo.primary;
				monitorDefined = false;
			}
			else
			{
				monitor = (wParam & 0x0ffff) - ID_MONITOR_FIRST;
				monitorDefined = true;
			}

			const int monitorIndex = monitor - 1;
			if (monitor >= 0 && (monitor == 0 || monitor <= (int)monitors.size() && monitors[monitorIndex].active))
			{
				m_AutoSelectScreen = false;
				m_Position.SetMonitor(monitorDefined ? std::optional<int>{ monitor } : std::nullopt);
				WriteOptions(OPTION_POSITION | OPTION_AUTOSELECTSCREEN);
			}
		}
		else if (wParam >= IDM_SKIN_CUSTOMCONTEXTMENU_FIRST && wParam <= IDM_SKIN_CUSTOMCONTEXTMENU_LAST)
		{
			UString action;

			const auto rainmeterID = IniNameRegistry::InternSection<"Rainmeter">();
			auto reader = m_Parser.GetOptionReader(USTR("Rainmeter"), rainmeterID);

			int position = (int)wParam - IDM_SKIN_CUSTOMCONTEXTMENU_FIRST + 1;
			if (position == 1)
			{
				reader.ReadActionString<"ContextAction">(action);
			}
			else
			{
				WCHAR buffer[128] = { 0 };
				_snwprintf_s(buffer, _TRUNCATE, USTR("ContextAction%i"), position);
				reader.ReadActionString(action, buffer);
			}

			if (!action.empty())
			{
				GetRainmeter().ExecuteCommand(action.c_str(), this);
			}
		}
		else
		{
			// Forward to tray window, which handles all the other commands
			HWND tray = GetRainmeter().GetTrayIcon()->GetWindow();

			if (wParam == IDM_QUIT || wParam == IDM_RESTART)
			{
				PostMessage(tray, WM_COMMAND, wParam, lParam);
			}
			else
			{
				SendMessage(tray, WM_COMMAND, wParam, lParam);
			}
		}
		break;
	}

	return 0;
}

void Skin::SetClickThrough(bool b)
{
	const bool changed = m_ClickThrough != b;

	m_ClickThrough = b;
	WriteOptions(OPTION_CLICKTHROUGH);

	if (!m_ClickThrough)
	{
		// Remove transparent flag
		RemoveWindowExStyle(WS_EX_TRANSPARENT);
	}

	if (m_MouseOver)
	{
		SetMouseLeaveEvent(m_ClickThrough);
	}

	if (changed)
	{
		MeasurePlugin::HandleSkinSettingChange(this, RmSkinSettingChange::ClickThrough);
	}
}

void Skin::SetKeepOnScreen(bool b)
{
	m_KeepOnScreen = b;
	WriteOptions(OPTION_KEEPONSCREEN);

	if (m_KeepOnScreen)
	{
		const POINT oldPos = GetPositionAsPhysical();
		ClampPositionToScreenBounds(m_Position.GetSpace());
		const POINT pos = GetPositionAsPhysical();

		if (pos.x != oldPos.x || pos.y != oldPos.y)
		{
			MoveWindow(pos.x, pos.y, SkinPositionSpace::Physical);
		}
	}
}

void Skin::SetAutoSelectScreen(bool b)
{
	m_AutoSelectScreen = b;
	WriteOptions(OPTION_POSITION | OPTION_AUTOSELECTSCREEN);
}

void Skin::SetFavorite(bool b)
{
	m_Favorite = b;

	DialogManage::UpdateSkins(this);

	GetRainmeter().UpdateFavorites(m_FolderPath, m_FileName, b);
}

void Skin::SetWindowOcclusionState(SkinWindowOcclusionState state)
{
	const SkinWindowOcclusionState previousState = m_WindowOcclusionState;
	m_WindowOcclusionState = state;

	if (IsSkinWindowInvisible(previousState) && state == SkinWindowOcclusionState::Visible && GetRainmeter().IsRedrawable())
	{
		if (m_SkippedUpdateCount > 0)
		{
			Update();
		}

		if (m_HasPendingRedraw)
		{
			Redraw();
		}
	}

	if (previousState != SkinWindowOcclusionState::Unknown && state != previousState)
	{
		GetRainmeter().ExecuteCommand(m_OnVisibilityChangeAction.c_str(), this);
	}
}

void Skin::DisableOcclusionTracking()
{
	if (m_OcclusionTrackingDisabled) return;
	m_OcclusionTrackingDisabled = true;

	// Stop tracking the window and treat the skin as visible until the next refresh, which also
	// flushes the update and the redraw that were skipped while it was occluded.
	WindowOcclusionTracker::UntrackWindow(m_Window);
	SetWindowOcclusionState(SkinWindowOcclusionState::Visible);
}

void Skin::SetWindowDraggable(bool b)
{
	const bool changed = m_WindowDraggable != b;
	m_WindowDraggable = b;
	WriteOptions(OPTION_DRAGGABLE);

	if (changed)
	{
		MeasurePlugin::HandleSkinSettingChange(this, RmSkinSettingChange::Draggable);
	}
}

void Skin::SetSavePosition(bool b)
{
	m_SavePosition = b;
	WriteOptions(OPTION_POSITION | OPTION_SAVEPOSITION);
}

void Skin::SavePositionIfAppropriate()
{
	if (m_SavePosition)
	{
		WriteOptions(OPTION_POSITION);
	}
	else
	{
		ComputeOptionValueFromPosition();
		DialogManage::UpdateSkins(this);
	}
}

void Skin::SetSnapEdges(bool b)
{
	m_SnapEdges = b;
	WriteOptions(OPTION_SNAPEDGES);
}

void Skin::SetZoom(int zoom)
{
	zoom = std::clamp(zoom, 10, 500);
	if (GetRainmeter().GetForceDefaultZoom() || m_Zoom.has_value() && *m_Zoom == zoom) return;

	m_Zoom = zoom;
	UpdateZoom();
	WriteOptions(OPTION_ZOOM);
}

void Skin::ClearZoom()
{
	if (!m_Zoom.has_value()) return;

	m_Zoom.reset();
	UpdateZoom();
	WriteOptions(OPTION_ZOOM);
}

void Skin::UpdateZoom()
{
	const auto defaultZoom = GetRainmeter().GetDefaultZoom();
	const auto zoom = GetRainmeter().GetForceDefaultZoom() ? defaultZoom : m_Zoom.value_or(defaultZoom);
	const auto zoomScale = zoom / 100.0f;
	if (m_ZoomScale == zoomScale) return;

	ApplyZoomScale(zoomScale, false);
}

void Skin::ApplyZoomScale(float zoom, bool writeOptions)
{
	zoom = std::max(zoom, 0.1f);
	if (zoom == m_ZoomScale && writeOptions) return;

	m_ZoomScale = zoom;
	UpdateWindowDpiAndBounds();

	if (m_State == STATE_RUNNING)
	{
		Redraw();
	}

	if (writeOptions)
	{
		WriteOptions(OPTION_ZOOM);
	}
}

void Skin::UpdateFadeDuration()
{
	if (m_NewFadeDuration >= 0)
	{
		m_FadeDuration = m_NewFadeDuration;
		WriteOptions(OPTION_FADEDURATION);
		m_NewFadeDuration = -1;
	}
}

void Skin::SetWindowHide(HIDEMODE hide)
{
	m_WindowHide = hide;
	UpdateWindowTransparency(m_AlphaValue);
	WriteOptions(OPTION_ONHOVER);
}

void Skin::SetWindowZPosition(ZPOSITION zPos)
{
	const bool changed = m_WindowZPosition != zPos;

	ChangeSingleZPos(zPos);
	WriteOptions(OPTION_ALWAYSONTOP);

	if (changed)
	{
		MeasurePlugin::HandleSkinSettingChange(this, RmSkinSettingChange::ZPosition);
	}
}

LRESULT Skin::OnSysCommand(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if ((wParam & 0xFFF0) != SC_MOVE)
	{
		return DefWindowProc(m_Window, uMsg, wParam, lParam);
	}

	// --- SC_MOVE ---

	const POINT startPos = GetPositionAsPhysical();

	// Prepare the dragging flags
	m_Dragging = true;
	m_MoveLoopEntered = false;
	m_SuppressMoveLoopClick = false;
	m_DragStartValid = (wParam & 0x000F) == 2;  // triggered by mouse
	if (m_DragStartValid)
	{
		// A posted move command may arrive after the press is already over.
		if (!(GetKeyState(VK_LBUTTON) & 0x8000)) m_SuppressMoveLoopClick = true;
		m_DragStartCursor = System::GetCursorPosition();
		m_DragStartWindowPos = startPos;
		m_DragStartWindowSize.cx = GetPhysicalWindowW();
		m_DragStartWindowSize.cy = GetPhysicalWindowH();
		m_DragCursorOffset.x = m_DragStartCursor.x - m_DragStartWindowPos.x;
		m_DragCursorOffset.y = m_DragStartCursor.y - m_DragStartWindowPos.y;
		m_DragCursorOffsetDpi = m_WindowDpi;
		if (IsSelected())
		{
			const bool mixedDpi = HasMixedDpi();

			// Keep the original offsets even when a DPI change re-anchors the system drag.
			const RECT dragged = GetPhysicalWindowBounds();
			for (const auto& [_, skin] : GetRainmeter().GetAllSkins())
			{
				if (skin != this && skin->IsSelected())
				{
					const RECT other = skin->GetPhysicalWindowBounds();
					const auto anchor = mixedDpi ?
						SkinSelectionOverlay::GetDragAnchor(dragged, other) : SkinSelectionOverlay::DragAnchor::None;
					m_DragSelectionOffsets.emplace(skin->m_Window,
						SelectionOffset{ { other.left - dragged.left, other.top - dragged.top }, anchor });
				}
			}
		}
	}

	// If the 'Show window contents while dragging' system option is
	// not checked, temporarily enable it while dragging the skin.
	BOOL sysDrag = TRUE;
	SystemParametersInfo(SPI_GETDRAGFULLWINDOWS, NULL, &sysDrag, NULL);
	if (!sysDrag)
	{
		SystemParametersInfo(SPI_SETDRAGFULLWINDOWS, TRUE, NULL, NULL);
	}

	// Run the DefWindowProc so the dragging works
	LRESULT result = DefWindowProc(m_Window, uMsg, wParam, lParam);

	const POINT endPos = GetPositionAsPhysical();
	const bool moved = endPos.x != startPos.x || endPos.y != startPos.y;

	// A focus handoff can start a move loop on a stationary click. Compare with the
	// original press, since the DPI transition code can re-anchor m_DragStartCursor.
	const bool buttonDown = m_DragStartValid && (GetKeyState(VK_LBUTTON) & 0x8000);
	const POINT cursor = System::GetCursorPosition();
	const bool postClick = m_DragStartValid && !buttonDown && !moved && !m_SuppressMoveLoopClick &&
		(!m_MoveLoopEntered || (!(GetKeyState(VK_ESCAPE) & 0x8000) &&
			cursor.x == GET_X_LPARAM(lParam) && cursor.y == GET_Y_LPARAM(lParam)));
	if (postClick)
	{
		// Post the WM_NCLBUTTONUP message so the LeftMouseUpAction works.
		PostMessage(m_Window, WM_NCLBUTTONUP, (WPARAM)HTCAPTION, lParam);
	}
	else if (m_MoveLoopEntered || moved || m_SuppressMoveLoopClick)
	{
		// Escape can end the move loop before the physical button is released.
		m_IgnoreDragRelease = buttonDown;

		if (moved)
		{
			NudgeWindowCenterFromMonitorBoundary();
			SavePositionIfAppropriate();
		}

		POINT pos = System::GetCursorPosition();
		MapWindowPoints(nullptr, m_Window, &pos, 1);
		pos = PhysicalToLogical(pos);

		HandleButtons(pos, BUTTONPROC_UP, false);  // redraw only
	}

	// Clear the dragging flags
	m_Dragging = false;
	m_DragStartValid = false;
	m_DragCursorOffsetDpi = 0;
	m_DragSelectionOffsets.clear();

	// Disable the 'Show window contents while dragging' system option if
	// it was already disabled before dragging.
	if (!sysDrag)
	{
		SystemParametersInfo(SPI_SETDRAGFULLWINDOWS, FALSE, NULL, NULL);
	}

	return result;
}

// Keep the center away from monitor boundaries so DPI-unaware coordinate virtualization cannot
// interpret the dropped window as belonging to the wrong monitor.
void Skin::NudgeWindowCenterFromMonitorBoundary()
{
	const auto* current = MonitorUtil::GetMultiMonitorInfo().GetByHandle(m_WindowMonitor);
	if (!current) return;

	const RECT& bounds = m_WindowMonitorScreenBounds;
	POINT pos = GetPositionAsPhysical();
	const int centerX = pos.x + GetPhysicalWindowW() / 2;
	const int centerY = pos.y + GetPhysicalWindowH() / 2;
	int dx = 0;
	int dy = 0;

	if (abs(centerX - bounds.left) < 2) dx = 2 - (centerX - bounds.left);
	if (abs(bounds.right - centerX) < 2) dx = -(2 - (bounds.right - centerX));
	if (abs(centerY - bounds.top) < 2) dy = 2 - (centerY - bounds.top);
	if (abs(bounds.bottom - centerY) < 2) dy = -(2 - (bounds.bottom - centerY));

	if (dx != 0 || dy != 0)
	{
		pos.x += dx;
		pos.y += dy;
		m_Position.SetPhysical(pos);
		UpdateWindowBounds(SWP_NOSENDCHANGING);
	}
}

LRESULT Skin::OnMoving(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (m_DragStartValid && lParam)
	{
		const auto* rect = (const RECT*)lParam;
		const POINT cursor = System::GetCursorPosition();

		// WM_MOVING can report the original rectangle even when the mouse never moved.
		if (rect->left != m_DragStartWindowPos.x || rect->top != m_DragStartWindowPos.y ||
			cursor.x != m_DragStartCursor.x || cursor.y != m_DragStartCursor.y)
		{
			m_SuppressMoveLoopClick = true;
		}
	}

	return DefWindowProc(m_Window, uMsg, wParam, lParam);
}

LRESULT Skin::OnCancelMode(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (m_Dragging) m_SuppressMoveLoopClick = true;
	return DefWindowProc(m_Window, uMsg, wParam, lParam);
}

LRESULT Skin::OnEnterSizeMove(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (m_Dragging)
	{
		m_MoveLoopEntered = true;

		// Set cursor to default
		SetCursor(LoadCursor(nullptr, IDC_ARROW));
	}

	return 0;
}

LRESULT Skin::OnExitSizeMove(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// The cached canvas can still have the old dimensions after an invisible resize.
	if (m_HasPendingRedraw)
	{
		Redraw();
	}
	else
	{
		UpdateWindowContents();
	}

	return 0;
}

LRESULT Skin::OnWindowPosChanged(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	const auto* windowPos = (const WINDOWPOS*)lParam;
	if ((windowPos->flags & SWP_NOZORDER) == 0)
	{
		WindowOcclusionTracker::HandleWindowZOrderChange(m_Window);
	}

	return DefWindowProc(m_Window, uMsg, wParam, lParam);
}

LRESULT Skin::OnNcHitTest(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	POINT screenPos = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
	if (m_WindowDraggable && !GetRainmeter().GetDisableDragging())
	{
		POINT pos = screenPos;
		MapWindowPoints(nullptr, m_Window, &pos, 1);
		pos = PhysicalToLogical(pos);

		int x1 = m_DragMargins.left;
		if (x1 < 0) x1 += m_WindowW;

		int x2 = m_WindowW - m_DragMargins.right;
		if (x2 > m_WindowW) x2 -= m_WindowW;

		if (pos.x >= x1 && pos.x < x2)
		{
			int y1 = m_DragMargins.top;
			if (y1 < 0) y1 += m_WindowH;

			int y2 = m_WindowH - m_DragMargins.bottom;
			if (y2 > m_WindowH) y2 -= m_WindowH;

			if (pos.y >= y1 && pos.y < y2)
			{
				return HTCAPTION;
			}
		}
	}
	return HTCLIENT;
}

LRESULT Skin::OnWindowPosChanging(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	LPWINDOWPOS wp = (LPWINDOWPOS)lParam;

	if (m_PreventWindowMove)
	{
		wp->flags |= SWP_NOMOVE;
	}

	if (m_State != STATE_REFRESHING)
	{
		if (m_WindowZPosition == ZPOSITION_NORMAL && GetRainmeter().IsNormalStayDesktop() && System::GetShowDesktop())
		{
			if (!(wp->flags & (SWP_NOOWNERZORDER | SWP_NOACTIVATE)))
			{
				// Set window on top of all other ZPOSITION_ONDESKTOP, ZPOSITION_BOTTOM, and ZPOSITION_NORMAL windows
				wp->hwndInsertAfter = System::GetBackmostTopWindow();
			}
		}
		else if (m_WindowZPosition == ZPOSITION_ONDESKTOP || m_WindowZPosition == ZPOSITION_ONBOTTOM)
		{
			// Do not change the z-order. This keeps the window on bottom.
			wp->flags |= SWP_NOZORDER;
		}
	}

	if ((wp->flags & SWP_NOMOVE) == 0)
	{
		if (m_DragStartValid)
		{
			const POINT cursor = System::GetCursorPosition();
			wp->x = m_DragStartWindowPos.x + (cursor.x - m_DragStartCursor.x);
			wp->y = m_DragStartWindowPos.y + (cursor.y - m_DragStartCursor.y);
		}

		if (m_SnapEdges && !c_IsInSelectionMode && !(IsCtrlKeyDown() || IsShiftKeyDown()))
		{
			// only process movement (ignore anything without winpos values)
			if (wp->cx != 0 && wp->cy != 0)
			{
				const auto windowW = GetPhysicalWindowW();
				const auto windowH = GetPhysicalWindowH();

				// Search display monitor that has the largest area of intersection with the window
				const auto& monitors = MonitorUtil::GetMultiMonitorInfo().monitors;

				const RECT windowRect = { wp->x, wp->y, wp->x + (windowW ? windowW : 1), wp->y + (windowH ? windowH : 1) };
				const RECT* workArea = nullptr;

				size_t maxSize = 0;
				for (auto iter = monitors.cbegin(); iter != monitors.cend(); ++iter)
				{
					RECT r = { 0 };
					if ((*iter).active && IntersectRect(&r, &windowRect, &(*iter).screen))
					{
						size_t size = (r.right - r.left) * (r.bottom - r.top);
						if (size > maxSize)
						{
							workArea = &(*iter).work;
							maxSize = size;
						}
					}
				}

				// Snap to other windows
				for (auto iter = GetRainmeter().GetAllSkins().cbegin(); iter != GetRainmeter().GetAllSkins().cend(); ++iter)
				{
					// Do not snap to |this| and to other selected skins
					if ((*iter).second != this && !(*iter).second->IsSelected())
					{
						SnapToWindow((*iter).second, wp);
					}
				}

				// Snap to work area if window is on the appropriate screen
				if (workArea)
				{
					const int snapDistance = MulDiv(g_SnapDistance, m_WindowDpi, USER_DEFAULT_SCREEN_DPI);
					int w = workArea->right - windowW;
					int h = workArea->bottom - windowH;

					if ((wp->x < snapDistance + workArea->left) && (wp->x > workArea->left - snapDistance)) wp->x = workArea->left;
					if ((wp->y < snapDistance + workArea->top) && (wp->y > workArea->top - snapDistance)) wp->y = workArea->top;
					if ((wp->x < snapDistance + w) && (wp->x > -snapDistance + w)) wp->x = w;
					if ((wp->y < snapDistance + h) && (wp->y > -snapDistance + h)) wp->y = h;
				}
			}
		}

		if (m_KeepOnScreen)
		{
			ClampPositionToScreenBounds(wp->x, wp->y, SkinPositionSpace::Physical);
		}
	}

	return 0;
}

void Skin::SnapToWindow(Skin* skin, LPWINDOWPOS wp)
{
	const int snapDistance = MulDiv(g_SnapDistance, m_WindowDpi, USER_DEFAULT_SCREEN_DPI);
	const POINT pos = skin->GetPositionAsPhysical();
	const int x = pos.x;
	const int y = pos.y;
	const int w = skin->GetPhysicalWindowW();
	const int h = skin->GetPhysicalWindowH();
	const int ourW = GetPhysicalWindowW();
	const int ourH = GetPhysicalWindowH();

	if (wp->y < y + h && wp->y + ourH > y)
	{
		if ((wp->x < snapDistance + x) && (wp->x > x - snapDistance)) wp->x = x;
		if ((wp->x < snapDistance + x + w) && (wp->x > x + w - snapDistance)) wp->x = x + w;

		if ((wp->x + ourW < snapDistance + x) && (wp->x + ourW > x - snapDistance)) wp->x = x - ourW;
		if ((wp->x + ourW < snapDistance + x + w) && (wp->x + ourW > x + w - snapDistance)) wp->x = x + w - ourW;
	}

	if (wp->x < x + w && wp->x + ourW > x)
	{
		if ((wp->y < snapDistance + y) && (wp->y > y - snapDistance)) wp->y = y;
		if ((wp->y < snapDistance + y + h) && (wp->y > y + h - snapDistance)) wp->y = y + h;

		if ((wp->y + ourH < snapDistance + y) && (wp->y + ourH > y - snapDistance)) wp->y = y - ourH;
		if ((wp->y + ourH < snapDistance + y + h) && (wp->y + ourH > y + h - snapDistance)) wp->y = y + h - ourH;
	}
}

LRESULT Skin::OnDwmColorChange(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (m_BlurMode != BLURMODE_NONE && IsBlur())
	{
		DWORD color = 0;
		BOOL opaque = FALSE;
		if (DwmGetColorizationColor(&color, &opaque) != S_OK)
		{
			opaque = TRUE;
		}

		BlurBehindWindow(!opaque ? TRUE : FALSE);
	}

	return 0;
}

LRESULT Skin::OnDwmCompositionChange(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (m_BlurMode != BLURMODE_NONE && IsBlur())
	{
		BOOL enabled = FALSE;
		if (DwmIsCompositionEnabled(&enabled) != S_OK)
		{
			enabled = FALSE;
		}

		BlurBehindWindow(enabled);
	}

	return 0;
}

void Skin::BlurBehindWindow(BOOL fEnable)
{
	DWM_BLURBEHIND bb = { 0 };
	bb.fEnable = fEnable;

	if (fEnable)
	{
		// Restore blur with whatever the region was prior to disabling
		bb.dwFlags = DWM_BB_ENABLE | DWM_BB_BLURREGION;
		bb.hRgnBlur = m_BlurRegion;
		DwmEnableBlurBehindWindow(m_Window, &bb);
	}
	else
	{
		// Disable blur
		bb.dwFlags = DWM_BB_ENABLE;
		DwmEnableBlurBehindWindow(m_Window, &bb);
	}
}

// During resolution changes do nothing.
// (OnDelayedMove function is used instead.)
LRESULT Skin::OnDisplayChange(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	return 0;
}

LRESULT Skin::OnSettingChange(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// When some display metrics change, Windows tries to be helpful and may initiate a window move
	// by itself. When this happens, the window first receives WM_SETTINGSCHANGE, then later
	// WM_WINDOWPOSCHANGING, and later yet our own WM_METERWINDOW_DELAYED_MOVE. Lets prevent moves
	// between WM_SETTINGSCHANGE and WM_METERWINDOW_DELAYED_MOVE to avoid this issue.
	if (wParam == SPI_SETLOGICALDPIOVERRIDE)
	{
		m_PreventWindowMove = true;

		SetTimer(m_Window, TIMER_PREVENT_MOVE, INTERVAL_PREVENT_MOVE, [](HWND window, UINT, UINT_PTR timerId, DWORD)
			{
				KillTimer(window, timerId);
				auto* skin = (Skin*)GetWindowLongPtr(window, GWLP_USERDATA);
				if (skin) skin->m_PreventWindowMove = false;
			});
	}
	return 0;
}

LRESULT Skin::OnDpiScaledSize(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// WM_DPICHANGED has proven to be unreliable across Windows versions so we instead track DPI
	// changes ourselves. On Windows 11, however, WM_DPICHANGED will automatically call
	// SetWindowPos if window wasn't repositioned/resized in the handler. This would of course
	// break our custom handling so we prevent that from happening by passing the existing size
	// here. See also: https://stackoverflow.com/questions/78690029
	auto* size = (SIZE*)lParam;
	RECT bounds = {};
	GetWindowRect(m_Window, &bounds);
	size->cx = bounds.right - bounds.left;
	size->cy = bounds.bottom - bounds.top;
	return TRUE;
}

LRESULT Skin::OnDpiChanged(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// See above.
	return 0;
}

LRESULT Skin::OnLeftButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	m_IgnoreDragRelease = false;

	if (IsSelected())
	{
		// The selection overlay owns selected-skin mouse handling.
		return DefWindowProc(m_Window, uMsg, wParam, lParam);
	}

	const auto pos = GetMouseMessageSkinPosition(uMsg, lParam);
	HandleButtons(pos, BUTTONPROC_DOWN);

	if (!IsCtrlKeyDown())
	{
		// Editing claims the click before the dragging fallthrough below, otherwise placing the
		// caret in a draggable skin would move the window instead.
		MeterTextEdit* editMeter = GetInputMeterAt(pos.x, pos.y, MOUSE_LMB_DOWN);
		if (editMeter)
		{
			if (!editMeter->IsFocused())
			{
				// Nothing is being edited here yet, so the button belongs to the window and the
				// skin drags as it would from any other meter. Focus is taken on the button up
				// instead, and only if the drag never started: OnSysCommand posts a synthetic
				// WM_NCLBUTTONUP in exactly that case and swallows it in every other.
				if (m_WindowDraggable)
				{
					SetMouseLeaveEvent(true);
					return DefWindowProc(m_Window, uMsg, wParam, lParam);
				}

				return 0;
			}

			// A third click soon after (and near) a double-click takes the whole line. Windows
			// sends no triple-click message, so it has to be recognised here.
			const ULONGLONG now = GetTickCount64();
			const bool tripleClick =
				m_InputLastDoubleClickTime != 0ULL &&
				now - m_InputLastDoubleClickTime <= (ULONGLONG)GetDoubleClickTime() &&
				abs(pos.x - m_InputLastDoubleClickPos.x) <= GetSystemMetrics(SM_CXDOUBLECLK) &&
				abs(pos.y - m_InputLastDoubleClickPos.y) <= GetSystemMetrics(SM_CYDOUBLECLK);

			if (tripleClick)
			{
				m_InputLastDoubleClickTime = 0ULL;
				if (editMeter->SelectLineAtCaret())
				{
					Redraw();
				}

				// No drag is started, so the line selection survives any jitter before the button
				// comes back up. The double-click path returns early for the same reason.
				return 0;
			}

			// Shift-clicking extends the existing selection instead of starting a new one.
			if (editMeter->SetCaretFromPoint(pos.x, pos.y, IsShiftKeyDown()))
			{
				Redraw();
			}

			// Captured so that a drag which leaves the window keeps extending the selection.
			m_InputDragging = true;
			SetCapture(m_Window);

			return 0;
		}

		// Clicking anywhere else in the skin drops the caret.
		DismissInputFocus();
	}

	if (IsCtrlKeyDown() ||  // Ctrl is pressed, so only run default action
		(!DoAction(pos.x, pos.y, MOUSE_LMB_DOWN, false) && m_WindowDraggable))
	{
		// Cancel the mouse event beforehand
		SetMouseLeaveEvent(true);

		// Allow dragging to work
		return DefWindowProc(m_Window, uMsg, wParam, lParam);
	}

	return 0;
}

void Skin::EndInputDrag()
{
	if (!m_InputDragging) return;

	m_InputDragging = false;
	if (GetCapture() == m_Window)
	{
		ReleaseCapture();

		// A mouse measure may have wanted the capture all along; give it back.
		UpdateMouseMeasureCapture();
	}
}

LRESULT Skin::OnLeftButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (m_IgnoreDragRelease)
	{
		m_IgnoreDragRelease = false;
		return 0;
	}

	if (m_Dragging) m_SuppressMoveLoopClick = true;
	if (m_InputDragging)
	{
		EndInputDrag();

		// Clear any pressed button visuals without running actions at the release point.
		const auto pos = GetMouseMessageSkinPosition(uMsg, lParam);
		HandleButtons(pos, BUTTONPROC_UP, false);
		return 0;
	}

	// Select/Deselect the skin if CTRL+ALT is pressed when the
	// left mouse button is depressed. (Draws an overlay over the skin.)
	if (IsCtrlKeyDown() && IsAltKeyDown())
	{
		if (!IsSelected())
		{
			Select();

			// In case some child window has focus, ensure that we have focus because we rely on losing
			// focus to deselect.
			SetFocus(m_Window);

			// Select any skins that belong to any group |this| belongs to
			const auto& groups = m_DragGroup.GetGroups();
			if (!groups.empty())  // Select all skins in group
			{
				for (const auto& skins : GetRainmeter().GetAllSkins())
				{
					Skin* skin = skins.second;
					if (skin != this)  // Do not select |this| skin twice
					{
						skin->SelectSkinsGroup(groups);
					}
				}
			}
		}
		else
		{
			Deselect();
		}

		return 0;
	}

	if (m_HasInputMeters && !IsCtrlKeyDown())
	{
		const auto pos = GetMouseMessageSkinPosition(uMsg, lParam);
		MeterTextEdit* editMeter = GetInputMeterAt(pos.x, pos.y, MOUSE_LMB_UP);
		if (editMeter)
		{
			// Reaching here means the button came up without a drag having started, so this was a
			// click: give the meter the caret. A drag that moved the skin never gets this far.
			// Moving to another field dismisses the one being left.
			MeterTextEdit* outgoing = m_InputFocusMeter;
			UString dismissCommand;
			UString focusCommand;

			// Placed from what is on screen, which is why it comes before the meter takes the caret:
			// a field scrolled away from its start scrolls back to wherever its caret was left the
			// moment it is focused, and the click would then land on text that had moved under it.
			// Also before the focus command runs, so an OnFocusAction that selects the text has the
			// last word over the caret this places.
			if (!editMeter->IsFocused())
			{
				editMeter->SetCaretFromPoint(pos.x, pos.y);
			}

			if (SetInputFocus(editMeter, &dismissCommand))
			{
				focusCommand = editMeter->GetOnFocusAction();

				// The window has to hold keyboard focus for typing to reach it at all.
				// WM_MOUSEACTIVATE already returns MA_ACTIVATE, but the click may have landed
				// while another window was focused.
				SetFocus(m_Window);

				if (m_DynamicWindowSize)
				{
					SetResizeWindowMode(RESIZEMODE_CHECK);
				}

				Redraw();
			}

			// Run last, in the order the two things happened: either may refresh or close the skin,
			// which destroys both meters and this window, so nothing may be touched afterwards.
			if (!dismissCommand.empty())
			{
				GetRainmeter().ExecuteActionCommand(dismissCommand.c_str(), outgoing);
			}

			if (!focusCommand.empty())
			{
				GetRainmeter().ExecuteActionCommand(focusCommand.c_str(), editMeter);
			}

			// Swallowed either way, so that a click which only moves the caret does not also fire
			// the meter's LeftMouseUpAction.
			return 0;
		}
	}

	HandleButtonClickMessage(uMsg, lParam, BUTTONPROC_UP, MOUSE_LMB_UP);
	return 0;
}

void Skin::HandleButtonClickMessage(UINT uMsg, LPARAM lParam, BUTTONPROC buttonProc, MOUSEACTION action)
{
	if (IsSelected()) return;

	const auto pos = GetMouseMessageSkinPosition(uMsg, lParam);
	HandleButtons(pos, buttonProc);
	DoAction(pos.x, pos.y, action, false);
}

void Skin::HandleButtonDoubleClickMessage(UINT uMsg, LPARAM lParam, BUTTONPROC buttonProc, MOUSEACTION action, MOUSEACTION fallback)
{
	if (IsSelected()) return;

	const auto pos = GetMouseMessageSkinPosition(uMsg, lParam);
	HandleButtons(pos, buttonProc);
	if (!DoAction(pos.x, pos.y, action, false))
	{
		DoAction(pos.x, pos.y, fallback, false);
	}
}

LRESULT Skin::OnLeftButtonDoubleClick(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	m_IgnoreDragRelease = false;

	if (m_HasInputMeters && !IsCtrlKeyDown() && !IsSelected())
	{
		const auto pos = GetMouseMessageSkinPosition(uMsg, lParam);

		// Both actions, since a meter with only the down one takes the double-click as well; see
		// HandleButtonDoubleClickMessage().
		MeterTextEdit* editMeter =
			GetInputMeterAt(pos.x, pos.y, (MOUSEACTION)(MOUSE_LMB_DBLCLK | MOUSE_LMB_DOWN));
		if (editMeter)
		{
			// The caret is placed here rather than relied on from the preceding click: focus is
			// taken on the button up, which OnSysCommand only posts, so it may not have arrived
			// yet. Placing it makes the selected word the one under the pointer either way.
			UString focusCommand;
			if (SetInputFocus(editMeter)) focusCommand = editMeter->GetOnFocusAction();

			SetFocus(m_Window);
			editMeter->SetCaretFromPoint(pos.x, pos.y);
			if (editMeter->SelectWordAtCaret())
			{
				Redraw();
			}

			// Run last: the action may refresh or close the skin.
			if (!focusCommand.empty())
			{
				GetRainmeter().ExecuteActionCommand(focusCommand.c_str(), editMeter);
			}

			// Remembered so that a third click can widen the selection to the whole line.
			m_InputLastDoubleClickTime = GetTickCount64();
			m_InputLastDoubleClickPos = pos;

			return 0;
		}
	}

	HandleButtonDoubleClickMessage(uMsg, lParam, BUTTONPROC_DOWN, MOUSE_LMB_DBLCLK, MOUSE_LMB_DOWN);
	return 0;
}

LRESULT Skin::OnRightButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	HandleButtonClickMessage(uMsg, lParam, BUTTONPROC_MOVE, MOUSE_RMB_DOWN);
	return 0;
}

LRESULT Skin::OnRightButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// For selected skins, we don't want to process any actions and only allow the context menu.
	if (IsSelected()) return DefWindowProc(m_Window, uMsg, wParam, lParam);

	const auto pos = GetMouseMessageSkinPosition(uMsg, lParam);
	HandleButtons(pos, BUTTONPROC_MOVE);

	if (IsCtrlKeyDown() || !DoAction(pos.x, pos.y, MOUSE_RMB_UP, false))
	{
		// Allow the context menu to open.
		return DefWindowProc(m_Window, WM_RBUTTONUP, wParam, lParam);
	}

	return 0;
}

LRESULT Skin::OnRightButtonDoubleClick(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	HandleButtonDoubleClickMessage(uMsg, lParam, BUTTONPROC_MOVE, MOUSE_RMB_DBLCLK, MOUSE_RMB_DOWN);
	return 0;
}

LRESULT Skin::OnMiddleButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	HandleButtonClickMessage(uMsg, lParam, BUTTONPROC_MOVE, MOUSE_MMB_DOWN);
	return 0;
}

LRESULT Skin::OnMiddleButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	HandleButtonClickMessage(uMsg, lParam, BUTTONPROC_MOVE, MOUSE_MMB_UP);
	return 0;
}

LRESULT Skin::OnMiddleButtonDoubleClick(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	HandleButtonDoubleClickMessage(uMsg, lParam, BUTTONPROC_MOVE, MOUSE_MMB_DBLCLK, MOUSE_MMB_DOWN);
	return 0;
}

LRESULT Skin::OnXButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	const WORD button = GET_XBUTTON_WPARAM(wParam);
	if (button == XBUTTON1) HandleButtonClickMessage(uMsg, lParam, BUTTONPROC_MOVE, MOUSE_X1MB_DOWN);
	if (button == XBUTTON2) HandleButtonClickMessage(uMsg, lParam, BUTTONPROC_MOVE, MOUSE_X2MB_DOWN);
	return 0;
}

LRESULT Skin::OnXButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	const WORD button = GET_XBUTTON_WPARAM(wParam);
	if (button == XBUTTON1) HandleButtonClickMessage(uMsg, lParam, BUTTONPROC_MOVE, MOUSE_X1MB_UP);
	if (button == XBUTTON2) HandleButtonClickMessage(uMsg, lParam, BUTTONPROC_MOVE, MOUSE_X2MB_UP);
	return 0;
}

LRESULT Skin::OnXButtonDoubleClick(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	const WORD button = GET_XBUTTON_WPARAM(wParam);
	if (button == XBUTTON1) HandleButtonDoubleClickMessage(uMsg, lParam, BUTTONPROC_MOVE, MOUSE_X1MB_DBLCLK, MOUSE_X1MB_DOWN);
	if (button == XBUTTON2) HandleButtonDoubleClickMessage(uMsg, lParam, BUTTONPROC_MOVE, MOUSE_X2MB_DBLCLK, MOUSE_X2MB_DOWN);
	return 0;
}

LRESULT Skin::OnCaptureChanged(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if ((HWND)lParam != m_Window)
	{
		if (m_Dragging && lParam) m_SuppressMoveLoopClick = true;
		ClearMouseMeasureCapture();

		// Losing the capture ends the drag; the selection stays where it got to.
		m_InputDragging = false;
	}

	return 0;
}

LRESULT Skin::OnSetWindowFocus(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg)
	{
	case WM_SETFOCUS:
		if (!m_OnFocusAction.empty())
		{
			GetRainmeter().ExecuteCommand(m_OnFocusAction.c_str(), this);
		}
		break;

	case WM_KILLFOCUS:
		// The caret only means anything while the skin can receive keystrokes.
		DismissInputFocus();

		if (!m_OnUnfocusAction.empty())
		{
			GetRainmeter().ExecuteCommand(m_OnUnfocusAction.c_str(), this);
		}
		DeselectSkinsIfAppropriate((HWND)wParam);
		break;
	}

	return 0;
}

LRESULT Skin::OnContextMenu(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	POINT pos = { 0 };
	RECT rect = { 0 };
	GetWindowRect(m_Window, &rect);

	if ((lParam & 0xFFFFFFFF) == 0xFFFFFFFF)  // WM_CONTEXTMENU is generated from the keyboard (Shift+F10/VK_APPS)
	{
		// Set menu position to (0,0) on the window
		pos.x = rect.left;
		pos.y = rect.top;
	}
	else
	{
		pos.x = GET_X_LPARAM(lParam);
		pos.y = GET_Y_LPARAM(lParam);

		// Transform the point to client rect
		POINT posc = {pos.x - rect.left, pos.y - rect.top};
		posc = PhysicalToLogical(posc);

		HandleButtons(posc, BUTTONPROC_MOVE);

		// If RMB up or RMB down or double-click cause actions, do not show the menu!
		if (!IsCtrlKeyDown() &&  // Ctrl is pressed, so ignore any actions
			(DoAction(posc.x, posc.y, MOUSE_RMB_UP, false) || DoAction(posc.x, posc.y, MOUSE_RMB_DOWN, true) || DoAction(posc.x, posc.y, MOUSE_RMB_DBLCLK, true)))
		{
			return 0;
		}
	}

	GetRainmeter().ShowContextMenu(pos, this);

	return 0;
}

// Executes the action if such are defined. Returns true, if action was executed.
// If the test is true, the action is not executed.
bool Skin::DoAction(int x, int y, MOUSEACTION action, bool test)
{
	Meter* meter = nullptr;
	UString command;

	// Check if the hitpoint was over some meter
	std::vector<Meter*>::const_reverse_iterator j = m_Meters.rbegin();
	for ( ; j != m_Meters.rend(); ++j)
	{
		// Hidden meters are ignored
		if ((*j)->IsHidden()) continue;

		const Mouse& mouse = (*j)->GetMouse();
		UString mouseActionCommand;
		if (mouse.GetActionCommand(action, mouseActionCommand) && (*j)->HitTest(x, y))
		{
			meter = (*j);
			command = std::move(mouseActionCommand);
			break;
		}
	}

	if (command.empty())
	{
		UString mouseActionCommand;
		if (m_Mouse.GetActionCommand(action, mouseActionCommand) && HitTest(x, y))
		{
			command = std::move(mouseActionCommand);
		}
	}

	if (!command.empty())
	{
		if (!test)
		{
			if (meter)
			{
				GetRainmeter().ExecuteActionCommand(command.c_str(), meter);
			}
			else
			{
				GetRainmeter().ExecuteCommand(command.c_str(), this);
			}
		}

		return true;
	}

	return false;
}

void Skin::UpdateMouseMeasureCapture()
{
	bool wantsCapture = false;
	for (auto* measure : m_Measures)
	{
		if (measure->GetTypeID() == TypeID<MeasureMouse>() &&
			((MeasureMouse*)measure)->WantsDragCapture())
		{
			wantsCapture = true;
			break;
		}
	}

	if (wantsCapture)
	{
		if (!m_MouseMeasureCapture)
		{
			SetCapture(m_Window);
			m_MouseMeasureCapture = true;
		}
	}
	else if (m_MouseMeasureCapture)
	{
		m_MouseMeasureCapture = false;
		if (GetCapture() == m_Window)
		{
			ReleaseCapture();
		}
	}
}

MeterTextEdit* Skin::GetInputMeterAt(int x, int y, MOUSEACTION actions)
{
	if (!m_HasInputMeters) return nullptr;

	for (auto j = m_Meters.rbegin(); j != m_Meters.rend(); ++j)
	{
		Meter* meter = *j;
		if (meter->IsHidden() || !meter->HitTest(x, y)) continue;

		if (meter->GetTypeID() == TypeID<MeterTextEdit>())
		{
			auto* editMeter = (MeterTextEdit*)meter;
			if (editMeter->AcceptsInput()) return editMeter;

			// A field that takes no input is not in the way of one further back either.
			continue;
		}

		if (m_HasButtons && meter->GetTypeID() == TypeID<MeterButton>())
		{
			// A Button meter runs ButtonCommand instead of a mouse action, and only over the
			// opaque part of its image.
			MeterButton* button = (MeterButton*)meter;
			if (button->HasCommand() && button->HitTest2(x, y)) return nullptr;
		}

		if (meter->GetMouse().HasEnabledAction(actions)) return nullptr;
	}

	return nullptr;
}

void Skin::DismissInputFocus()
{
	MeterTextEdit* meter = m_InputFocusMeter;
	if (!meter) return;

	UString command;
	SetInputFocus(nullptr, &command);

	if (m_DynamicWindowSize)
	{
		SetResizeWindowMode(RESIZEMODE_CHECK);
	}

	Redraw();

	// Run last: the action may refresh or close the skin, which destroys both the meter and this
	// window, so nothing may be touched afterwards.
	if (!command.empty())
	{
		GetRainmeter().ExecuteActionCommand(command.c_str(), meter);
	}
}

bool Skin::SetInputFocus(MeterTextEdit* meter, UString* dismissCommand)
{
	if (m_InputFocusMeter == meter) return false;

	if (m_InputFocusMeter)
	{
		if (dismissCommand) m_InputFocusMeter->HandleDismiss(*dismissCommand);

		m_InputFocusMeter->SetFocus(false);
	}

	m_InputFocusMeter = meter;

	if (m_InputFocusMeter)
	{
		m_InputFocusMeter->SetFocus(true);

		if (m_DynamicWindowSize)
		{
			SetResizeWindowMode(RESIZEMODE_CHECK);
		}

		// The caret is drawn by the normal redraw path, which only runs on skin updates, so it
		// needs a timer of its own to blink. The timer is polled faster than the blink interval
		// and only redraws on the ticks where the phase actually flipped.
		const UINT blinkTime = InputUtil::GetCaretBlinkTime();
		if (blinkTime != 0U)
		{
			SetTimer(m_Window, TIMER_CARET, std::max(blinkTime / 4U, 25U), nullptr);
		}
	}
	else
	{
		KillTimer(m_Window, TIMER_CARET);
	}

	return true;
}

void Skin::ClearMouseMeasureCapture()
{
	if (!m_MouseMeasureCapture) return;

	for (auto* measure : m_Measures)
	{
		if (measure->GetTypeID() == TypeID<MeasureMouse>())
		{
			((MeasureMouse*)measure)->ClearCapture();
		}
	}

	// No measure wants the capture now, so this drops it along with |m_MouseMeasureCapture|.
	UpdateMouseMeasureCapture();
}

bool Skin::DoMoveAction(int x, int y, MOUSEACTION action)
{
	bool buttonFound = false;

	// Check if the hitpoint was over some meter
	std::vector<Meter*>::const_reverse_iterator j = m_Meters.rbegin();
	for ( ; j != m_Meters.rend(); ++j)
	{
		if (!(*j)->IsHidden() && (*j)->HitTest(x, y))
		{
			if (action == MOUSE_OVER)
			{
				RegisterMouseInput();

				if (!m_MouseOver)
				{
					// If the mouse is over a meter it's also over the main window
					//LogDebugF(L"@Enter: %s", m_FolderPath.c_str());
					m_MouseOver = true;
					SetMouseLeaveEvent(false);

					if (!m_Mouse.GetOverAction().empty())
					{
						UINT currCounter = m_MouseMoveCounter;
						GetRainmeter().ExecuteCommand(m_Mouse.GetOverAction().c_str(), this);
						return (currCounter == m_MouseMoveCounter);
					}
				}

				// Handle button
				MeterButton* button = nullptr;
				if (m_HasButtons && (*j)->GetTypeID() == TypeID<MeterButton>())
				{
					button = (MeterButton*)(*j);
					if (button)
					{
						if (!buttonFound)
						{
							button->SetFocus(true);
							buttonFound = true;
						}
						else
						{
							button->SetFocus(false);
						}
					}
				}

				if (!(*j)->IsMouseOver())
				{
					const Mouse& mouse = (*j)->GetMouse();
					if (!mouse.GetOverAction().empty() ||
						!mouse.GetLeaveAction().empty() ||
						button)
					{
						//LogDebugF(L"MeterEnter: %s - [%s]", m_FolderPath.c_str(), (*j)->GetName());
						(*j)->SetMouseOver(true);

						if (!mouse.GetOverAction().empty())
						{
							UINT currCounter = m_MouseMoveCounter;
							GetRainmeter().ExecuteActionCommand(mouse.GetOverAction().c_str(), (*j));
							return (currCounter == m_MouseMoveCounter);
						}
					}
				}
			}
		}
		else
		{
			if (action == MOUSE_LEAVE)
			{
				if ((*j)->IsMouseOver())
				{
					// Handle button
					if (m_HasButtons && (*j)->GetTypeID() == TypeID<MeterButton>())
					{
						MeterButton* button = (MeterButton*)(*j);
						button->SetFocus(false);
					}

					//LogDebugF(L"MeterLeave: %s - [%s]", m_FolderPath.c_str(), (*j)->GetName());
					(*j)->SetMouseOver(false);

					const Mouse& mouse = (*j)->GetMouse();
					if (!mouse.GetLeaveAction().empty())
					{
						GetRainmeter().ExecuteActionCommand(mouse.GetLeaveAction().c_str(), (*j));
						return true;
					}
				}
			}
		}
	}

	if (HitTest(x, y))
	{
		// If no meters caused actions, do the default actions
		if (action == MOUSE_OVER)
		{
			RegisterMouseInput();

			if (!m_MouseOver)
			{
				//LogDebugF(L"Enter: %s", m_FolderPath.c_str());
				m_MouseOver = true;
				SetMouseLeaveEvent(false);

				if (!m_Mouse.GetOverAction().empty())
				{
					UINT currCounter = m_MouseMoveCounter;
					GetRainmeter().ExecuteCommand(m_Mouse.GetOverAction().c_str(), this);
					return (currCounter == m_MouseMoveCounter);
				}
			}
		}
	}
	else
	{
		if (action == MOUSE_LEAVE)
		{
			// Mouse leave happens when the mouse is outside the window
			if (m_MouseOver)
			{
				//LogDebugF(L"Leave: %s", m_FolderPath.c_str());
				m_MouseOver = false;
				SetMouseLeaveEvent(true);
				UnregisterMouseInput();

				if (!m_Mouse.GetLeaveAction().empty())
				{
					GetRainmeter().ExecuteCommand(m_Mouse.GetLeaveAction().c_str(), this);
					return true;
				}
			}
		}
	}

	return false;
}

LRESULT Skin::OnMouseInput(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	const POINT pos = System::GetCursorPosition();

	// Only process for unfocused skin window.
	if (m_Window == WindowFromPoint(pos) && m_Window != GetFocus())
	{
		RAWINPUT ri = { 0 };
		UINT riSize = sizeof(ri);
		const UINT dataSize = GetRawInputData((HRAWINPUT)lParam, RID_INPUT, &ri, &riSize, sizeof(RAWINPUTHEADER));
		if (dataSize != (UINT)-1 && ri.header.dwType == RIM_TYPEMOUSE)
		{
			const WPARAM wheelDelta = MAKEWPARAM(0, HIWORD((short)ri.data.mouse.usButtonData));
			const LPARAM wheelPos = MAKELPARAM(pos.x, pos.y);
			if (ri.data.mouse.usButtonFlags == RI_MOUSE_WHEEL)
			{
				OnMouseScrollMove(WM_INPUT, wheelDelta, wheelPos);
			}
			else if (ri.data.mouse.usButtonFlags == RI_MOUSE_HORIZONTAL_WHEEL)
			{
				OnMouseHScrollMove(WM_MOUSEHWHEEL, wheelDelta, wheelPos);
			}
		}
	}

	// DefWindowProc must be called after processing WM_INPUT.
	DefWindowProc(m_Window, uMsg, wParam, lParam);
	return 0;
}

LRESULT Skin::OnMove(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	const POINT oldPos = GetPositionAsPhysical();
	if (m_DragStartValid && (GET_X_LPARAM(lParam) != oldPos.x || GET_Y_LPARAM(lParam) != oldPos.y))
	{
		m_SuppressMoveLoopClick = true;
	}

	// Moves other than a drag are ones we initiated after resolving the position options.
	m_Position.SetPhysical(
		{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) },
		m_Dragging ? SkinPositionOrigin::Move : SkinPositionOrigin::Options);

	if (m_State == STATE_RUNNING)
	{
		std::optional<POINT> center;
		std::optional<POINT> resizedPosition;
		bool updateMonitor = true;

		if (m_DragStartValid)
		{
			const POINT cursor = System::GetCursorPosition();
			center = cursor;
			center->x -= m_DragCursorOffset.x - m_DragStartWindowSize.cx / 2;
			center->y -= m_DragCursorOffset.y - m_DragStartWindowSize.cy / 2;

			const auto& monitorInfo = MonitorUtil::GetMultiMonitorInfo();
			const auto* target = monitorInfo.GetFromPoint(*center);
			if (target && target->handle != m_WindowMonitor)
			{
				// Only switch DPI once the center of the window resized for the target monitor has crossed
				// onto that monitor too.
				center->x = cursor.x - MulDiv(m_DragCursorOffset.x, target->dpi, m_DragCursorOffsetDpi) + GetPhysicalWindowW(target->dpi) / 2;
				center->y = cursor.y - MulDiv(m_DragCursorOffset.y, target->dpi, m_DragCursorOffsetDpi) + GetPhysicalWindowH(target->dpi) / 2;

				const auto* resizedTarget = monitorInfo.GetFromPoint(*center);
				if (!resizedTarget || resizedTarget->handle != target->handle)
				{
					updateMonitor = false;
				}
			}
		}
		else if (m_SelectionDragAnchor != SkinSelectionOverlay::DragAnchor::None)
		{
			const POINT pos = GetPositionAsPhysical();
			const SIZE size = { GetPhysicalWindowW(), GetPhysicalWindowH() };
			center = POINT{ pos.x + size.cx / 2, pos.y + size.cy / 2 };
			const auto& monitorInfo = MonitorUtil::GetMultiMonitorInfo();
			const auto* target = monitorInfo.GetFromPoint(*center);
			if (target && target->dpi != m_WindowDpi)
			{
				// Keep the shared edge fixed. As with the dragged skin, wait until the
				// resized center also belongs to the target monitor to avoid oscillation.
				const SIZE resized = { GetPhysicalWindowW(target->dpi), GetPhysicalWindowH(target->dpi) };
				resizedPosition = pos;
				if (m_SelectionDragAnchor == SkinSelectionOverlay::DragAnchor::Right)
				{
					resizedPosition->x += size.cx - resized.cx;
				}
				else if (m_SelectionDragAnchor == SkinSelectionOverlay::DragAnchor::Bottom)
				{
					resizedPosition->y += size.cy - resized.cy;
				}
				const POINT resizedCenter = {
					resizedPosition->x + resized.cx / 2, resizedPosition->y + resized.cy / 2 };
				updateMonitor = monitorInfo.GetFromPoint(resizedCenter) == target;
			}
		}

		const UINT oldDpi = m_WindowDpi;
		if (updateMonitor && UpdateWindowMonitor(center) && m_WindowDpi != oldDpi)
		{
			if (m_DragStartValid)
			{
				const POINT cursor = System::GetCursorPosition();
				m_Position.SetPhysical({
					cursor.x - MulDiv(m_DragCursorOffset.x, m_WindowDpi, m_DragCursorOffsetDpi),
					cursor.y - MulDiv(m_DragCursorOffset.y, m_WindowDpi, m_DragCursorOffsetDpi) });

				// Re-anchor the system drag at the scaled grab point. The separately tracked
				// original-window center remains unchanged for monitor selection.
				m_DragStartCursor = cursor;
				m_DragStartWindowPos = GetPositionAsPhysical();
				UpdateWindowBounds(SWP_NOSENDCHANGING);
			}
			else if (resizedPosition)
			{
				m_Position.SetPhysical(*resizedPosition, SkinPositionOrigin::Options);
				UpdateWindowBounds(SWP_NOSENDCHANGING);
			}
			else
			{
				UpdateWindowBounds(SWP_NOMOVE | SWP_NOSENDCHANGING);
			}

			Redraw();
		}
	}

	if (m_Dragging)
	{
		ComputeOptionValueFromPosition();
	}

	if (!c_IsInSelectionMode && IsSelected())
	{
		const POINT pos = GetPositionAsPhysical();
		const int newX = pos.x - oldPos.x;
		const int newY = pos.y - oldPos.y;

		c_IsInSelectionMode = true;

		for (const auto& skins : GetRainmeter().GetAllSkins())
		{
			Skin* skin = skins.second;
			if (skin->IsSelected() && skin != this)
			{
				const auto it = m_DragSelectionOffsets.find(skin->m_Window);
				if (it != m_DragSelectionOffsets.end())
				{
					const auto& selection = it->second;
					POINT target = SkinSelectionOverlay::GetDragPosition(
						pos, selection.offset, m_DragCursorOffsetDpi, m_WindowDpi);
					if (selection.anchor != SkinSelectionOverlay::DragAnchor::None)
					{
						target = SkinSelectionOverlay::GetAnchoredPosition(target, selection.anchor,
							GetPhysicalWindowBounds(), { skin->GetPhysicalWindowW(), skin->GetPhysicalWindowH() });
					}

					// MoveWindow sends WM_MOVE synchronously. Only anchor this selection move.
					skin->m_SelectionDragAnchor = selection.anchor;
					skin->MoveWindow(target.x, target.y, SkinPositionSpace::Physical);
					skin->m_SelectionDragAnchor = SkinSelectionOverlay::DragAnchor::None;
				}
				else
				{
					skin->MoveSelectedWindow(newX, newY);
				}
			}
		}

		c_IsInSelectionMode = false;
	}

	return 0;
}

LRESULT Skin::OnTimeChange(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	for (auto* measure : m_Measures)
	{
		if (measure->GetTypeID() == TypeID<MeasureTime>())
		{
			((MeasureTime*)measure)->UpdateDelta();
		}
	}

	return 0;
}

LRESULT Skin::OnPowerBroadcast(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (wParam == PBT_APMRESUMEAUTOMATIC && !m_OnWakeAction.empty())
	{
		GetRainmeter().DelayedExecuteCommand(m_OnWakeAction.c_str(), this);
		return TRUE;
	}

	return FALSE;
}

LRESULT Skin::OnChar(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (m_InputFocusMeter && m_InputFocusMeter->HandleChar((WCHAR)wParam))
	{
		// The meter may have grown or shrunk with the text.
		if (m_DynamicWindowSize)
		{
			SetResizeWindowMode(RESIZEMODE_CHECK);
		}

		Redraw();
	}

	return 0;
}

LRESULT Skin::OnKeyDown(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// Editing takes the keys ahead of the selection-mode nudging below, which cannot be active at
	// the same time since Select() drops the caret.
	if (m_InputFocusMeter)
	{
		const auto key = (InputUtil::Key)wParam;
		if (key == InputUtil::Key::Escape)
		{
			DismissInputFocus();
			return 0;
		}

		if (!IsShiftKeyDown() && m_InputFocusMeter->IsSubmitKey(key))
		{
			// Note that this may refresh or close the skin.
			m_InputFocusMeter->Submit();
			return 0;
		}

		if (m_InputFocusMeter->HandleKeyDown(key, IsCtrlKeyDown(), IsShiftKeyDown()))
		{
			if (m_DynamicWindowSize)
			{
				SetResizeWindowMode(RESIZEMODE_CHECK);
			}

			Redraw();
			return 0;
		}
	}

	if (IsSelected())
	{
		int newX = 0;
		int newY = 0;
		int delta = IsCtrlKeyDown() ? g_SnapDistance : 1;

		switch (wParam)
		{
		case VK_LEFT:  newX -= delta; break;
		case VK_RIGHT: newX += delta; break;
		case VK_UP:    newY -= delta; break;
		case VK_DOWN:  newY += delta; break;
		default:
			return 0;
		}

		c_IsInSelectionMode = true;
		NudgeSelectedSkins(newX, newY);
		c_IsInSelectionMode = false;
	}

	return 0;
}

LRESULT Skin::OnMouseActivate(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	// Make sure the skin is sent the WM_SETFOCUS when activated from a inactive window
	return MA_ACTIVATE;
}

LRESULT CALLBACK Skin::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	Skin* instance = (Skin*)GetWindowLongPtr(hWnd, GWLP_USERDATA);

	BEGIN_MESSAGEPROC
	MESSAGE(OnMouseInput, WM_INPUT)
	MESSAGE(OnMove, WM_MOVE)
	MESSAGE(OnTimer, WM_TIMER)
	MESSAGE(OnCommand, WM_COMMAND)
	MESSAGE(OnSysCommand, WM_SYSCOMMAND)
	MESSAGE(OnMoving, WM_MOVING)
	MESSAGE(OnCancelMode, WM_CANCELMODE)
	MESSAGE(OnEnterSizeMove, WM_ENTERSIZEMOVE)
	MESSAGE(OnExitSizeMove, WM_EXITSIZEMOVE)
	MESSAGE(OnNcHitTest, WM_NCHITTEST)
	MESSAGE(OnSetCursor, WM_SETCURSOR)
	MESSAGE(OnEnterMenuLoop, WM_ENTERMENULOOP)
	MESSAGE(OnMouseMove, WM_MOUSEMOVE)
	MESSAGE(OnMouseMove, WM_NCMOUSEMOVE)
	MESSAGE(OnMouseLeave, WM_MOUSELEAVE)
	MESSAGE(OnMouseLeave, WM_NCMOUSELEAVE)
	MESSAGE(OnMouseScrollMove, WM_MOUSEWHEEL)
	MESSAGE(OnMouseHScrollMove, WM_MOUSEHWHEEL)
	MESSAGE(OnContextMenu, WM_CONTEXTMENU)
	MESSAGE(OnRightButtonDown, WM_NCRBUTTONDOWN)
	MESSAGE(OnRightButtonDown, WM_RBUTTONDOWN)
	MESSAGE(OnRightButtonUp, WM_RBUTTONUP)
	MESSAGE(OnContextMenu, WM_NCRBUTTONUP)
	MESSAGE(OnRightButtonDoubleClick, WM_RBUTTONDBLCLK)
	MESSAGE(OnRightButtonDoubleClick, WM_NCRBUTTONDBLCLK)
	MESSAGE(OnLeftButtonDown, WM_NCLBUTTONDOWN)
	MESSAGE(OnLeftButtonDown, WM_LBUTTONDOWN)
	MESSAGE(OnLeftButtonUp, WM_LBUTTONUP)
	MESSAGE(OnLeftButtonUp, WM_NCLBUTTONUP)
	MESSAGE(OnLeftButtonDoubleClick, WM_LBUTTONDBLCLK)
	MESSAGE(OnLeftButtonDoubleClick, WM_NCLBUTTONDBLCLK)
	MESSAGE(OnMiddleButtonDown, WM_NCMBUTTONDOWN)
	MESSAGE(OnMiddleButtonDown, WM_MBUTTONDOWN)
	MESSAGE(OnMiddleButtonUp, WM_MBUTTONUP)
	MESSAGE(OnMiddleButtonUp, WM_NCMBUTTONUP)
	MESSAGE(OnMiddleButtonDoubleClick, WM_MBUTTONDBLCLK)
	MESSAGE(OnMiddleButtonDoubleClick, WM_NCMBUTTONDBLCLK)
	MESSAGE(OnXButtonDown, WM_XBUTTONDOWN)
	MESSAGE(OnXButtonDown, WM_NCXBUTTONDOWN)
	MESSAGE(OnXButtonUp, WM_XBUTTONUP)
	MESSAGE(OnXButtonUp, WM_NCXBUTTONUP)
	MESSAGE(OnXButtonDoubleClick, WM_XBUTTONDBLCLK)
	MESSAGE(OnXButtonDoubleClick, WM_NCXBUTTONDBLCLK)
	MESSAGE(OnCaptureChanged, WM_CAPTURECHANGED)
	MESSAGE(OnWindowPosChanging, WM_WINDOWPOSCHANGING)
	MESSAGE(OnWindowPosChanged, WM_WINDOWPOSCHANGED)
	MESSAGE(OnCopyData, WM_COPYDATA)
	MESSAGE(OnDelayedRefresh, WM_METERWINDOW_DELAYED_REFRESH)
	MESSAGE(OnDelayedMove, WM_METERWINDOW_DELAYED_MOVE)
	MESSAGE(OnDwmColorChange, WM_DWMCOLORIZATIONCOLORCHANGED)
	MESSAGE(OnDwmCompositionChange, WM_DWMCOMPOSITIONCHANGED)
	MESSAGE(OnSettingChange, WM_SETTINGCHANGE)
	MESSAGE(OnDisplayChange, WM_DISPLAYCHANGE)
	MESSAGE(OnDpiScaledSize, WM_GETDPISCALEDSIZE)
	MESSAGE(OnDpiChanged, WM_DPICHANGED)
	MESSAGE(OnSetWindowFocus, WM_SETFOCUS)
	MESSAGE(OnSetWindowFocus, WM_KILLFOCUS)
	MESSAGE(OnTimeChange, WM_TIMECHANGE)
	MESSAGE(OnPowerBroadcast, WM_POWERBROADCAST)
	MESSAGE(OnKeyDown, WM_KEYDOWN)
	MESSAGE(OnChar, WM_CHAR)
	MESSAGE(OnMouseActivate, WM_MOUSEACTIVATE)
	END_MESSAGEPROC
}

LRESULT CALLBACK Skin::InitialWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (uMsg == WM_NCCREATE)
	{
		Skin* skin = (Skin*)((LPCREATESTRUCT)lParam)->lpCreateParams;
		SetWindowLongPtr(hWnd, GWLP_USERDATA, (LONG_PTR)skin);

		// Change the window procedure over to MainWndProc now that GWLP_USERDATA is set
		SetWindowLongPtr(hWnd, GWLP_WNDPROC, (LONG_PTR)WndProc);
		return TRUE;
	}

	return DefWindowProc(hWnd, uMsg, wParam, lParam);
}

LRESULT Skin::OnDelayedRefresh(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	Refresh(false);
	return 0;
}

// Handles delayed move.
// Do not save the position in this handler for the sake of preventing move by temporal
// resolution/workarea change.
LRESULT Skin::OnDelayedMove(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	KillTimer(m_Window, TIMER_PREVENT_MOVE);
	m_PreventWindowMove = false;
	m_Position.ResetCache();

	UpdateWindowMonitor();

	// The intended monitor may have returned even if the skin's current monitor is unchanged.
	m_Position.RestoreAuthoredWindowOptions();

	ComputePositionFromOptions(true);
	ResizeWindow(false);

	if (m_KeepOnScreen)
	{
		ClampPositionToScreenBounds(m_Position.GetSpace());
	}

	UpdateWindowBounds(SWP_NOSENDCHANGING);

	if (m_State == STATE_RUNNING)
	{
		Redraw();
	}

	if (!m_OnDisplayMetricsChangeAction.empty())
	{
		GetRainmeter().ExecuteCommand(m_OnDisplayMetricsChangeAction.c_str(), this);
	}

	return 0;
}

LRESULT Skin::OnCopyData(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	COPYDATASTRUCT* pCopyDataStruct = (COPYDATASTRUCT*)lParam;

	if (pCopyDataStruct && (pCopyDataStruct->dwData == 1) && (pCopyDataStruct->cbData > 0))
	{
		if (GetRainmeter().HasSkin(this))
		{
			const WCHAR* command = (const WCHAR*)pCopyDataStruct->lpData;
			GetRainmeter().ExecuteCommand(command, this);
		}
		else
		{
			// This meterwindow has been deactivated
			LogWarning(USTR("Unable to bang unloaded skin"));
		}

		return TRUE;
	}

	return FALSE;
}

void Skin::MakePathAbsolute(UString& path)
{
	if (path.empty() || PathUtil::IsAbsolute(path))
	{
		return;  // It's already absolute path (or it's empty)
	}
	else
	{
		UString absolute;
		absolute.reserve(GetRainmeter().GetSkinPath().size() + m_FolderPath.size() + 1 + path.size());
		absolute = GetRainmeter().GetSkinPath();
		absolute += m_FolderPath;
		absolute += USTR('\\');
		absolute += path;
		absolute.swap(path);
	}
}

UString Skin::GetFilePath()
{
	UString file = GetRainmeter().GetSkinPath() + m_FolderPath;
	file += USTR('\\');
	file += m_FileName;
	return file;
}

UString Skin::GetRootName()
{
	UString::size_type loc;
	if ((loc = m_FolderPath.find_first_of(USTR('\\'))) != UString::npos)
	{
		return m_FolderPath.substr(0, loc);
	}

	return m_FolderPath;
}

UString Skin::GetRootPath()
{
	UString path = GetRainmeter().GetSkinPath();

	UString::size_type loc;
	if ((loc = m_FolderPath.find_first_of(USTR('\\'))) != UString::npos)
	{
		path.append(m_FolderPath, 0, loc + 1);
	}
	else
	{
		path += m_FolderPath;
		path += USTR('\\');
	}

	return path;
}

UString Skin::GetSkinPath()
{
	UString path;
	if (!m_FolderPath.empty())
	{
		path += m_FolderPath;
		path += USTR("\\");
	}

	path += m_FileName;
	return path;
}

bool Skin::GetMathParserValue(const WCHAR* str, int len, double* value, void* context)
{
	auto skin = (Skin*)context;

	UStringView variable(str, len);
	if (!variable.empty() && variable[0] == USTR('$'))
	{
		variable.remove_prefix(1);
		if (const auto result = skin->GetParser().GetDollarVariable(variable))
		{
			errno = 0;
			WCHAR* end = nullptr;
			const double parsedValue = wcstod(result->c_str(), &end);
			if (errno != ERANGE && end && *end == USTR('\0'))
			{
				*value = parsedValue;
				return true;
			}
		}
	}

	if (auto* measure = skin->GetMeasure(UStringView(str, len)))
	{
		*value = measure->GetValue();
		return true;
	}

	return false;
}

bool Skin::IsNetworkMeasure(Measure* measure)
{
	return measure->GetTypeID() == TypeID<MeasureNet>() ||
		measure->GetTypeID() == TypeID<MeasureSysInfo>();
}
