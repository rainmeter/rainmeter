// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/Gfx/Types.h"
#include "CommandHandler.h"
#include "ConfigParser.h"
#include "Group.h"
#include "Mouse.h"
#include "SkinPosition.h"
#include "SkinSelectionOverlay.h"
#include "../Common/Gfx/Canvas.h"
#include "../Common/MathParser.h"

#define BEGIN_MESSAGEPROC if (instance) { switch (uMsg) {
#define MESSAGE(handler, msg) case msg: return instance->handler(uMsg, wParam, lParam);
#define REJECT_MESSAGE(msg) case msg: return 0;
#define END_MESSAGEPROC } } return DefWindowProc(hWnd, uMsg, wParam, lParam);

#define WM_METERWINDOW_DELAYED_REFRESH WM_APP + 1
#define WM_METERWINDOW_DELAYED_MOVE    WM_APP + 3

#define METERWINDOW_CLASS_NAME L"RainmeterMeterWindow"

#define RI_MOUSE_HORIZONTAL_WHEEL 0x0800

enum BUTTONPROC
{
	BUTTONPROC_DOWN,
	BUTTONPROC_UP,
	BUTTONPROC_MOVE
};

enum ZPOSITION
{
	ZPOSITION_ONDESKTOP = -2,
	ZPOSITION_ONBOTTOM = -1,
	ZPOSITION_NORMAL = 0,
	ZPOSITION_ONTOP = 1,
	ZPOSITION_ONTOPMOST = 2
};

enum BLURMODE
{
	BLURMODE_NONE = 0,
	BLURMODE_FULL,
	BLURMODE_REGION
};

enum BGMODE
{
	BGMODE_IMAGE = 0,
	BGMODE_COPY,
	BGMODE_SOLID,
	BGMODE_SCALED_IMAGE,
	BGMODE_TILED_IMAGE
};

enum HIDEMODE
{
	HIDEMODE_NONE = 0,
	HIDEMODE_HIDE,
	HIDEMODE_FADEIN,
	HIDEMODE_FADEOUT
};

enum BEVELTYPE
{
	BEVELTYPE_NONE,
	BEVELTYPE_UP,
	BEVELTYPE_DOWN
};

enum RESIZEMODE
{
	RESIZEMODE_NONE = 0,
	RESIZEMODE_CHECK,
	RESIZEMODE_RESET
};

enum class SkinWindowOcclusionState : BYTE
{
	Unknown = 0,
	Visible,
	Occluded,
	Hidden
};

// Both states mean the skin is not visible on screen, so updates and redraws can be skipped.
inline bool IsSkinWindowInvisible(SkinWindowOcclusionState state) { return state == SkinWindowOcclusionState::Occluded || state == SkinWindowOcclusionState::Hidden; }

class Rainmeter;
class Measure;
class Meter;
class MeterTextEdit;
class GeneralImage;
class SkinDropTarget;

namespace Gfx {
class FontCollection;
}

class Skin : public Group
{
public:
	Skin(const std::wstring& folderPath, const std::wstring& file, const bool hasSettings);
	~Skin();

	Skin(const Skin& other) = delete;
	Skin& operator=(Skin other) = delete;

	void Initialize();

	void DoBang(Bang bang, const std::vector<std::wstring>& args);
	void DoDelayedCommand(const WCHAR* command, UINT delay);

	void HideMeter(std::wstring_view name, bool group = false);
	void ShowMeter(std::wstring_view name, bool group = false);
	void ToggleMeter(std::wstring_view name, bool group = false);
	void MoveMeter(std::wstring_view name, int x, int y);
	void UpdateMeter(std::wstring_view name, bool group = false);
	void DisableMouseAction(std::wstring_view name, const std::wstring& options, bool group = false);
	void ClearMouseAction(std::wstring_view name, const std::wstring& options, bool group = false);
	void EnableMouseAction(std::wstring_view name, const std::wstring& options, bool group = false);
	void ToggleMouseAction(std::wstring_view name, const std::wstring& options, bool group = false);
	void DisableMeasure(std::wstring_view name, bool group = false);
	void EnableMeasure(std::wstring_view name, bool group = false);
	void ToggleMeasure(std::wstring_view name, bool group = false);
	void PauseMeasure(std::wstring_view name, bool group = false);
	void UnpauseMeasure(std::wstring_view name, bool group = false);
	void TogglePauseMeasure(std::wstring_view name, bool group = false);
	void UpdateMeasure(std::wstring_view name, bool group = false);
	void CommandMeasure(std::wstring_view name, const std::wstring& command, bool group = false);
	void Deactivate();
	void Refresh(bool init, bool all = false);
	void Redraw();
	void UpdateWindowContents();

	void SetVariable(std::wstring_view variable, std::wstring_view value);
	void SetOption(std::wstring_view section, std::wstring_view option, std::wstring_view value, bool group);

	void ResetRelativeMeters() { m_ResetRelativeMeters = true; }
	void InvalidateToolTips() { m_ToolTipsDirty = true; }

	void SetMouseLeaveEvent(bool cancel);
	void SetHasMouseScrollAction() { m_HasMouseScrollAction = true; }

	Section* GetCurrentSection() { return m_CurrentSection; }

	void MoveWindow(int x, int y, SkinPositionSpace posSpace);
	void MoveSelectedWindow(int dx, int dy);
	bool IsSelected() const { return m_SelectionOverlay != nullptr; }
	void SelectSkinsGroup(const ankerl::unordered_dense::set<std::wstring>& groups);
	void Select();
	void Deselect();

	void ChangeZPos(ZPOSITION zPos, bool all = false);

	struct ZPosOptions
	{
		// True when every skin is being moved, not just this one.
		bool all = false;

		// Give the skin keyboard focus as well as raising it. Only for the user picking this skin
		// directly: a skin that comes up on its own must not take focus from what the user is
		// doing.
		bool activate = false;
	};

	void ChangeSingleZPos(ZPOSITION zPos, ZPosOptions options = {});
	void FadeWindow(int from, int to);
	void HideFade();
	void ShowFade();

	void ResizeBlur(const std::wstring& arg, int mode);
	bool IsBlur() { return m_Blur; }
	void SetBlur(bool b) { m_Blur = b; }

	void SetResizeWindowMode(RESIZEMODE mode) { if (m_ResizeWindow != RESIZEMODE_RESET || mode != RESIZEMODE_CHECK) m_ResizeWindow = mode; }
	void RequestWindowSizeCheck() { if (m_DynamicWindowSize) SetResizeWindowMode(RESIZEMODE_CHECK); }

	Gfx::Canvas& GetCanvas() { return m_Canvas; }
	HWND GetWindow() { return m_Window; }

	ConfigParser& GetParser() { return m_Parser; }
	int GetSyntaxVersion() const { return m_Parser.GetSyntaxVersion(); }
	const MathParser& GetMathParser() const { return m_MathParser; }

	const std::wstring& GetFolderPath() { return m_FolderPath; }
	const std::wstring& GetFileName() { return m_FileName; }
	std::wstring GetFilePath();
	std::wstring GetRootName();
	std::wstring GetRootPath();
	const std::wstring& GetResourcesPath() const { return m_ResourcesPath; }
	std::wstring GetSkinPath();

	const std::vector<Measure*>& GetMeasures() { return m_Measures; }
	const std::vector<Meter*>& GetMeters() { return m_Meters; }

	void UpdateMouseMeasureCapture();

	// At most one meter per skin holds the caret. The setters return true if the focus changed,
	// in which case the caller needs to redraw.
	// Passing |dismissCommand| marks this as the user leaving the field: the outgoing meter fills
	// it with OnDismissAction, which the caller must run last since it may destroy the skin.
	// Without a sink the focus is dropped silently.
	bool SetInputFocus(MeterTextEdit* meter, std::wstring* dismissCommand = nullptr);
	bool ClearInputFocus() { return SetInputFocus(nullptr); }

	// Drops the caret because the user moved away from the field: runs OnDismissAction.
	// ClearInputFocus() drops it silently, for teardown and selection mode.
	void DismissInputFocus();
	bool ClearInputFocus(MeterTextEdit* meter) { return m_InputFocusMeter == meter ? SetInputFocus(nullptr) : false; }
	MeterTextEdit* GetInputFocusMeter() { return m_InputFocusMeter; }
	void EndInputDrag();

	ZPOSITION GetWindowZPosition() { return m_WindowZPosition; }
	int GetW() { return m_WindowW; }
	int GetH() { return m_WindowH; }
	int GetCurrentConfigW() const { return m_WindowW > 0 ? m_WindowW : m_SkinW; }
	int GetCurrentConfigH() const { return m_WindowH > 0 ? m_WindowH : m_SkinH; }
	SkinPosition& GetPosition() { return m_Position; }
	const SkinPosition& GetPosition() const { return m_Position; }
	POINT GetPositionAsPhysical() const;
	POINT GetPositionAsVirtualized() const;

	SIZE GetZoomedWindowSize() const;
	int GetZoomedWindowW() const;
	int GetZoomedWindowH() const;
	int GetPhysicalWindowW(UINT dpi = 0) const;
	int GetPhysicalWindowH(UINT dpi = 0) const;
	RECT GetPhysicalWindowBounds() const;
	int LogicalToPhysical(int value) const;
	RECT LogicalToPhysical(const RECT& rect) const;
	POINT PhysicalToLogical(POINT point) const;
	POINT PhysicalToRelativeLogical(POINT point) const;

	HMONITOR GetWindowMonitor() const { return m_WindowMonitor; }
	float GetScale() const { return m_EffectiveScale; }
	float GetDpiScale() const { return m_DpiScale; }
	float GetZoomScale() const { return m_ZoomScale; }
	bool HasZoom() const { return m_Zoom.has_value(); }

	SkinWindowOcclusionState GetWindowOcclusionState() const { return m_WindowOcclusionState; }
	bool IsWindowUnoccluded() const { return !IsSkinWindowInvisible(m_WindowOcclusionState); }
	void SetWindowOcclusionState(SkinWindowOcclusionState state);
	void DisableOcclusionTracking();

	bool GetClickThrough() { return m_ClickThrough; }
	bool GetKeepOnScreen() { return m_KeepOnScreen; }
	bool GetAutoSelectScreen() { return m_AutoSelectScreen; }
	bool GetWindowDraggable() { return m_WindowDraggable; }
	bool GetSavePosition() { return m_SavePosition; }
	bool GetSnapEdges() { return m_SnapEdges; }
	HIDEMODE GetWindowHide() { return m_WindowHide; }
	int GetAlphaValue() { return m_AlphaValue; }
	int GetUpdateCounter() { return m_UpdateCounter; }
	int GetTransitionUpdate() { return m_TransitionUpdate; }
	int GetDefaultUpdateDivider() { return m_DefaultUpdateDivider; }

	bool GetMeterToolTipHidden() { return m_ToolTipHidden; }

	bool GetFavorite() { return m_Favorite; }

	bool IsClosing() { return m_State == STATE_CLOSING; }

	bool UpdateMouseState();

	const Mouse& GetMouse() { return m_Mouse; }

	void MakePathAbsolute(std::wstring& path);

	Gfx::FontCollection* GetFontCollection() { return m_FontCollection; }

	Microsoft::WRL::ComPtr<SkinDropTarget> GetDropTarget();
	void ClearDropTarget();

	Section* GetSection(std::wstring_view sectionName) { return m_Parser.GetSection(sectionName); }
	Meter* GetMeter(std::wstring_view meterName) { return m_Parser.GetMeter(meterName); }
	Measure* GetMeasure(std::wstring_view measureName) { return m_Parser.GetMeasure(measureName); }

	static bool GetMathParserValue(const WCHAR* str, int len, double* value, void* context);

	friend class CurrentSectionScope;
	friend class DialogManage;
	friend class Rainmeter;
	friend class ContextMenu;
	friend class SkinDropTarget;
	friend class SkinSelectionOverlay;

protected:
	static LRESULT CALLBACK WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK InitialWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

	LRESULT OnMouseInput(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnMove(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnTimer(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnCommand(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnSysCommand(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnMoving(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnCancelMode(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnEnterSizeMove(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnExitSizeMove(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnNcHitTest(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnWindowPosChanging(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnWindowPosChanged(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnSetCursor(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnEnterMenuLoop(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnMouseMove(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnMouseLeave(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnMouseScrollMove(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnMouseHScrollMove(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnContextMenu(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnLeftButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnRightButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnMiddleButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnLeftButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnRightButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnMiddleButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnLeftButtonDoubleClick(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnRightButtonDoubleClick(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnMiddleButtonDoubleClick(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnXButtonDown(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnXButtonUp(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnXButtonDoubleClick(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnCaptureChanged(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnDelayedRefresh(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnDelayedMove(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnCopyData(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnDwmColorChange(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnDwmCompositionChange(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnSettingChange(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnDisplayChange(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnDpiScaledSize(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnDpiChanged(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnSetWindowFocus(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnTimeChange(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnPowerBroadcast(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnKeyDown(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnChar(UINT uMsg, WPARAM wParam, LPARAM lParam);
	LRESULT OnMouseActivate(UINT uMsg, WPARAM wParam, LPARAM lParam);

private:
	enum STATE
	{
		STATE_INITIALIZING,
		STATE_REFRESHING,
		STATE_RUNNING,
		STATE_CLOSING
	};

	enum OPTION
	{
		OPTION_POSITION         = 0x00000001,
		OPTION_ALPHAVALUE       = 0x00000002,
		OPTION_FADEDURATION     = 0x00000004,
		OPTION_CLICKTHROUGH     = 0x00000008,
		OPTION_DRAGGABLE        = 0x00000010,
		OPTION_ONHOVER          = 0x00000020,
		OPTION_SAVEPOSITION     = 0x00000040,
		OPTION_SNAPEDGES        = 0x00000080,
		OPTION_KEEPONSCREEN     = 0x00000100,
		OPTION_AUTOSELECTSCREEN = 0x00000200,
		OPTION_ALWAYSONTOP      = 0x00000400,
		OPTION_ANCHOR           = 0x00000800,
		OPTION_ZOOM             = 0x00001000,

		OPTION_ALL              = 0xFFFFFFFF
	};

	void InvalidateDeviceResources();
	bool ReinitializeCanvasDeviceContext();

	bool PrepareContainerTextures();
	bool DrawContainer(Meter* container);

	bool HitTest(int x, int y);
	bool HitTestDevice(int x, int y);

	void SnapToWindow(Skin* skin, LPWINDOWPOS wp);
	void ClampPositionToScreenBounds(int& x, int& y, SkinPositionSpace posSpace, HMONITOR specificMonitor = nullptr);
	POINT ClampPositionToScreenBounds(SkinPositionSpace posSpace, HMONITOR specificMonitor = nullptr);

	POINT GetMouseMessageSkinPosition(UINT uMsg, LPARAM lParam) const;

	// Raises the window within its z-order band. |activate| also gives it keyboard focus.
	void RaiseWindow(bool activate);

	void UpdateWindowBounds(UINT flags);
	bool UpdateWindowMonitor(std::optional<POINT> center = std::nullopt);
	void NudgeWindowCenterFromMonitorBoundary();
	bool HasMixedDpi() const;
	void NudgeSelectedSkins(int dx, int dy);
	void UpdateWindowDpi(UINT dpi = 0);
	void UpdateWindowDpiAndBounds(UINT dpi = 0);
	void ComputePositionFromOptions(bool inheritMonitorDpi = false);
	void ComputeOptionValueFromPosition();

	void PostUpdate(bool bActiveTransition);
	bool UpdateMeasure(Measure* measure, bool force);
	bool UpdateMeter(Meter* meter, bool& bActiveTransition, bool force);

	struct UpdateOptions
	{
		bool refresh = false;
		bool force = false;
	};

	void Update(UpdateOptions options = {});

	void UpdateWindowTransparency(int alpha);
	void ReadOptions(ConfigParser& parser, LPCWSTR section, bool isDefault);
	void ReadOptions(ConfigParser& parser, IniSectionID section, bool isDefault);
	void WriteOptions(INT setting = OPTION_ALL);
	void WriteDeferredOptions();
	void ReadUpdateOption(ConfigParser::OptionReader& reader);
	bool ReadSkin();
	bool ShowWindowIfAppropriate();
	HWND GetWindowFromPoint(POINT pos);
	void HandleButtons(POINT pos, BUTTONPROC proc, bool execute = true);
	void HandleButtonClickMessage(UINT uMsg, LPARAM lParam, BUTTONPROC buttonProc, MOUSEACTION action);
	void HandleButtonDoubleClickMessage(UINT uMsg, LPARAM lParam, BUTTONPROC buttonProc, MOUSEACTION action, MOUSEACTION fallback);
	void SetClickThrough(bool b);
	void SetKeepOnScreen(bool b);
	void SetAutoSelectScreen(bool b);
	void SetWindowDraggable(bool b);
	void SetSavePosition(bool b);
	void SavePositionIfAppropriate();
	void SetSnapEdges(bool b);
	void SetZoom(int zoom);
	void ClearZoom();
	void UpdateZoom();
	void ApplyZoomScale(float zoomScale, bool writeOptions);
	void UpdateFadeDuration();
	void SetWindowHide(HIDEMODE hide);
	void SetWindowZPosition(ZPOSITION zPos);
	void ClearMouseMeasureCapture();
	MeterTextEdit* GetInputMeterAt(int x, int y, MOUSEACTION actions);
	bool DoAction(int x, int y, MOUSEACTION action, bool test);
	bool DoMoveAction(int x, int y, MOUSEACTION action);
	bool ResizeWindow(bool reset);
	void IgnoreAeroPeek();
	void RegisterMouseInput();
	void UnregisterMouseInput();
	void AddWindowExStyle(LONG_PTR flag);
	void RemoveWindowExStyle(LONG_PTR flag);
	void BlurBehindWindow(BOOL fEnable);
	void SetFavorite(bool favorite);
	void DeselectSkinsIfAppropriate(HWND hwnd);
	void UpdateRelativeMeters();

	void ShowBlur();
	void HideBlur();

	void Dispose(bool refresh);

	bool IsNetworkMeasure(Measure* measure);

	bool m_IsFirstRun;  // Skin has no settings in Rainmeter.ini

	Gfx::Canvas m_Canvas;
	ConfigParser m_Parser;
	MathParser m_MathParser;

	bool m_ResetRelativeMeters;

	GeneralImage* m_Background;
	SIZE m_BackgroundSize;

	HWND m_Window;

	std::unique_ptr<SkinSelectionOverlay> m_SelectionOverlay;
	SkinDropTarget* m_DropTarget;

	int m_PendingWriteOptions;
	bool m_DeferWriteOptions;
	bool m_WriteOptionsScheduled;

	HPOWERNOTIFY m_SuspendResumeNotification;

	Mouse m_Mouse;
	bool m_MouseOver;
	bool m_HasMouseScrollAction;

	std::wstring m_OnRefreshAction;
	std::wstring m_OnCloseAction;
	std::wstring m_OnFocusAction;
	std::wstring m_OnUnfocusAction;
	std::wstring m_OnUpdateAction;
	std::wstring m_OnWakeAction;
	std::wstring m_OnDisplayMetricsChangeAction;
	std::wstring m_OnVisibilityChangeAction;

	Section* m_CurrentSection;

	std::wstring m_SkinGroup;
	std::wstring m_ResourcesPath;
	std::wstring m_BackgroundName;
	RECT m_BackgroundMargins;
	RECT m_DragMargins;

	SkinPosition m_Position;

	int m_WindowW;
	int m_WindowH;
	int m_SkinW;								// User defined width of skin
	int m_SkinH;								// User defined height of skin

	std::optional<int> m_Zoom;

	// The monitor is selected from the window center. Keep a copy of its metrics so display
	// changes can be handled without relying on WM_DPICHANGED.
	HMONITOR m_WindowMonitor;
	RECT m_WindowMonitorScreenBounds;
	RECT m_WindowMonitorWorkBounds;
	bool m_PreventWindowMove;

	UINT m_WindowDpi;
	float m_DpiScale;
	float m_ZoomScale;
	float m_EffectiveScale;

	bool m_WindowDraggable;
	int m_WindowUpdate;
	int m_TransitionUpdate;
	int m_DefaultUpdateDivider;
	bool m_ActiveTransition;
	bool m_HasNetMeasures;
	bool m_HasButtons;
	bool m_HasInputMeters;
	MeterTextEdit* m_InputFocusMeter;

	// |true| while the left button is held after starting a selection drag in m_InputFocusMeter.
	bool m_InputDragging;

	// When and where the last double-click on a TextEdit meter landed. Windows has no
	// triple-click message, so a third click is recognised by how soon and how near it follows.
	ULONGLONG m_InputLastDoubleClickTime;
	POINT m_InputLastDoubleClickPos;
	HIDEMODE m_WindowHide;
	bool m_WindowStartHidden;
	bool m_SavePosition;
	bool m_SnapEdges;
	int m_AlphaValue;
	int m_FadeDuration;
	int m_NewFadeDuration;
	ZPOSITION m_WindowZPosition;
	bool m_DynamicWindowSize;
	bool m_ClickThrough;
	bool m_KeepOnScreen;
	bool m_AutoSelectScreen;
	bool m_Dragging;
	bool m_MoveLoopEntered;
	bool m_SuppressMoveLoopClick;
	bool m_IgnoreDragRelease;
	bool m_DragStartValid;
	POINT m_DragStartCursor;
	POINT m_DragStartWindowPos;
	SIZE m_DragStartWindowSize;
	POINT m_DragCursorOffset;
	UINT m_DragCursorOffsetDpi;

	struct SelectionOffset
	{
		POINT offset;
		SkinSelectionOverlay::DragAnchor anchor;
	};
	ankerl::unordered_dense::map<HWND, SelectionOffset> m_DragSelectionOffsets;
	SkinSelectionOverlay::DragAnchor m_SelectionDragAnchor = SkinSelectionOverlay::DragAnchor::None;

	bool m_MouseMeasureCapture;
	BGMODE m_BackgroundMode;
	Gfx::Color m_SolidColor;
	Gfx::Color m_SolidColor2;
	FLOAT m_SolidAngle;

	BEVELTYPE m_SolidBevel;
	Gfx::Color m_BevelColor;
	Gfx::Color m_BevelColor2;

	bool m_OldWindowDraggable;
	bool m_OldKeepOnScreen;
	bool m_OldClickThrough;

	Gfx::Color m_SelectedColor;

	Group m_DragGroup;

	bool m_Blur;
	BLURMODE m_BlurMode;
	HRGN m_BlurRegion;

	ULONGLONG m_FadeStartTime;
	int m_FadeStartValue;
	int m_FadeEndValue;
	bool m_ActiveFade;

	int m_TransparencyValue;

	STATE m_State;
	bool m_InRefreshAction;

	bool m_Hidden;
	SkinWindowOcclusionState m_WindowOcclusionState;
	bool m_OcclusionTrackingDisabled;
	int m_InvisibleUpdate;
	ULONGLONG m_LastUpdateTime;
	UINT m_SkippedUpdateCount;
	bool m_HasPendingRedraw;
	bool m_ToolTipsDirty;
	RESIZEMODE m_ResizeWindow;

	std::map<UINT_PTR, std::wstring> m_DelayedCommands;

	std::vector<Measure*> m_Measures;
	std::vector<Meter*> m_Meters;

	const std::wstring m_FolderPath;
	const std::wstring m_FileName;

	int m_UpdateCounter;
	UINT m_MouseMoveCounter;

	Gfx::FontCollection* m_FontCollection;

	bool m_ToolTipHidden;

	bool m_Favorite;

	static int c_InstanceCount;
	static bool c_IsInSelectionMode;
	static HWND c_MouseInputWindow;
};

// Lua callbacks and nested actions can query CURRENTSECTION. Keep the active section available
// while they run, then restore the caller's section when control returns.
class CurrentSectionScope
{
public:
	CurrentSectionScope(Skin* skin, Section* section) :
		m_Skin(skin),
		m_Previous(skin->m_CurrentSection)
	{
		m_Skin->m_CurrentSection = section;
	}

	~CurrentSectionScope() { m_Skin->m_CurrentSection = m_Previous; }

	CurrentSectionScope(const CurrentSectionScope& other) = delete;
	CurrentSectionScope& operator=(CurrentSectionScope other) = delete;

private:
	Skin* m_Skin;
	Section* m_Previous;
};
