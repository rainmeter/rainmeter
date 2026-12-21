// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "ConfigParser.h"
#include "../Common/String.h"

enum MOUSEACTION : uint32_t
{
	MOUSE_LMB_UP = 1 << 0,
	MOUSE_LMB_DOWN = 1 << 1,
	MOUSE_LMB_DBLCLK = 1 << 2,
	MOUSE_MMB_UP = 1 << 3,
	MOUSE_MMB_DOWN = 1 << 4,
	MOUSE_MMB_DBLCLK = 1 << 5,
	MOUSE_RMB_UP = 1 << 6,
	MOUSE_RMB_DOWN = 1 << 7,
	MOUSE_RMB_DBLCLK = 1 << 8,
	MOUSE_X1MB_UP = 1 << 9,
	MOUSE_X1MB_DOWN = 1 << 10,
	MOUSE_X1MB_DBLCLK = 1 << 11,
	MOUSE_X2MB_UP = 1 << 12,
	MOUSE_X2MB_DOWN = 1 << 13,
	MOUSE_X2MB_DBLCLK = 1 << 14,

	MOUSE_MW_UP = 1 << 15,
	MOUSE_MW_DOWN = 1 << 16,
	MOUSE_MW_LEFT = 1 << 17,
	MOUSE_MW_RIGHT = 1 << 18,

	MOUSE_OVER = 1 << 19,
	MOUSE_LEAVE = 1 << 20,

	MOUSEACTION_ALL = ~(-1 << 21),
	MOUSEACTION_BUTTON = ~(-1 << 15),
	MOUSEACTION_NONE = 0
};

enum MOUSEACTIONSTATE
{
	MOUSEACTION_ENABLED,
	MOUSEACTION_DISABLED,
	MOUSEACTION_CLEARED
};

enum MOUSECURSOR
{
	MOUSECURSOR_ARROW,
	MOUSECURSOR_HAND,
	MOUSECURSOR_TEXT,
	MOUSECURSOR_HELP,
	MOUSECURSOR_BUSY,
	MOUSECURSOR_CROSS,
	MOUSECURSOR_PEN,
	MOUSECURSOR_NO,
	MOUSECURSOR_SIZE_ALL,
	MOUSECURSOR_SIZE_NESW,
	MOUSECURSOR_SIZE_NS,
	MOUSECURSOR_SIZE_NWSE,
	MOUSECURSOR_SIZE_WE,
	MOUSECURSOR_UPARROW,
	MOUSECURSOR_WAIT,
	MOUSECURSOR_CUSTOM
};

struct MouseAction
{
	MOUSEACTION type;
	UString action;
	MOUSEACTIONSTATE state;
	MOUSEACTIONSTATE previousState;

	MouseAction() : state(MOUSEACTION_ENABLED), previousState(MOUSEACTION_DISABLED) { }
};

class Mouse
{
public:
	Mouse(Skin* skin, Meter* meter = nullptr);
	~Mouse();

	Mouse(const Mouse& other) = delete;
	Mouse& operator=(Mouse other) = delete;

	void ReadOptions(ConfigParser& parser, ConfigParser::OptionReader& reader, bool isSkinLevel = false);

	static MOUSECURSOR GetCursorTypeFromName(Skin* skin, UStringView cursorName);

#ifdef _WIN32
	static HCURSOR GetSystemCursor(MOUSECURSOR cursorType);
	HCURSOR GetCursor(bool isButton = false) const;
#endif  // _WIN32

	MOUSECURSOR GetCursorType() const { return m_CursorType; }
	bool GetCursorState() const { return m_CursorState; }

	void DestroyCustomCursor();

	void DisableMouseAction(const UString& options);
	void ClearMouseAction(const UString& options);
	void EnableMouseAction(const UString& options);
	void ToggleMouseAction(const UString& options);

	bool GetActionCommand(MOUSEACTION type, UString& command) const;
	const UString& GetAction(MOUSEACTION action) const;

	bool HasEnabledAction(MOUSEACTION types) const { return HasAction(types, true); }

	bool HasButtonAction() const { return HasAction(MOUSEACTION_BUTTON); }
	bool HasScrollAction() const { return HasAction(MOUSE_MW_UP | MOUSE_MW_DOWN | MOUSE_MW_LEFT | MOUSE_MW_RIGHT); }

	const UString& GetLeftUpAction() const            { return GetAction(MOUSE_LMB_UP); }
	const UString& GetLeftDownAction() const          { return GetAction(MOUSE_LMB_DOWN); }
	const UString& GetLeftDoubleClickAction() const   { return GetAction(MOUSE_LMB_DBLCLK); }
	const UString& GetMiddleUpAction() const          { return GetAction(MOUSE_MMB_UP); }
	const UString& GetMiddleDownAction() const        { return GetAction(MOUSE_MMB_DOWN); }
	const UString& GetMiddleDoubleClickAction() const { return GetAction(MOUSE_MMB_DBLCLK); }
	const UString& GetRightUpAction() const           { return GetAction(MOUSE_RMB_UP); }
	const UString& GetRightDownAction() const         { return GetAction(MOUSE_RMB_DOWN); }
	const UString& GetRightDoubleClickAction() const  { return GetAction(MOUSE_RMB_DBLCLK); }
	const UString& GetX1UpAction() const              { return GetAction(MOUSE_X1MB_UP); }
	const UString& GetX1DownAction() const            { return GetAction(MOUSE_X1MB_DOWN); }
	const UString& GetX1DoubleClickAction() const     { return GetAction(MOUSE_X1MB_DBLCLK); }
	const UString& GetX2UpAction() const              { return GetAction(MOUSE_X2MB_UP); }
	const UString& GetX2DownAction() const            { return GetAction(MOUSE_X2MB_DOWN); }
	const UString& GetX2DoubleClickAction() const     { return GetAction(MOUSE_X2MB_DBLCLK); }

	const UString& GetMouseScrollUpAction() const     { return GetAction(MOUSE_MW_UP); }
	const UString& GetMouseScrollDownAction() const   { return GetAction(MOUSE_MW_DOWN); }
	const UString& GetMouseScrollLeftAction() const   { return GetAction(MOUSE_MW_LEFT); }
	const UString& GetMouseScrollRightAction() const  { return GetAction(MOUSE_MW_RIGHT); }

	const UString& GetOverAction() const              { return GetAction(MOUSE_OVER); }
	const UString& GetLeaveAction() const             { return GetAction(MOUSE_LEAVE); }

private:
	bool HasAction(uint32_t types, bool enabledOnly = false) const;

	void ReplaceMouseVariables(UString& result) const;
	const MouseAction* GetMouseActionForType(MOUSEACTION type) const;
	MOUSEACTION OptionStringToMouseActions(const UString& options) const;

	std::vector<MouseAction> m_MouseActions;
	uint32_t m_MouseActionTypes;

	MOUSECURSOR m_CursorType;
#ifdef _WIN32
	HCURSOR m_CustomCursor;
#endif  // _WIN32
	bool m_CursorState;

	Skin* m_Skin;
	Meter* m_Meter;
};
