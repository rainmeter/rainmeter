// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "ConfigParser.h"
#include "Skin.h"
#include "Meter.h"
#include "Logger.h"
#include "Mouse.h"
#include "../Common/StringParser.h"
#include "../Common/StringUtil.h"

namespace {

constexpr ConfigParser::EnumOption<MOUSECURSOR> g_Cursors[] =
{
	{ USTR("ARROW"), MOUSECURSOR_ARROW },
	{ USTR("HAND"), MOUSECURSOR_HAND },
	{ USTR("TEXT"), MOUSECURSOR_TEXT },
	{ USTR("HELP"), MOUSECURSOR_HELP },
	{ USTR("BUSY"), MOUSECURSOR_BUSY },
	{ USTR("CROSS"), MOUSECURSOR_CROSS },
	{ USTR("PEN"), MOUSECURSOR_PEN },
	{ USTR("NO"), MOUSECURSOR_NO },
	{ USTR("SIZE_ALL"), MOUSECURSOR_SIZE_ALL },
	{ USTR("SIZE_NESW"), MOUSECURSOR_SIZE_NESW },
	{ USTR("SIZE_NS"), MOUSECURSOR_SIZE_NS },
	{ USTR("SIZE_NWSE"), MOUSECURSOR_SIZE_NWSE },
	{ USTR("SIZE_WE"), MOUSECURSOR_SIZE_WE },
	{ USTR("UPARROW"), MOUSECURSOR_UPARROW },
	{ USTR("WAIT"), MOUSECURSOR_WAIT },
};

#ifdef _WIN32
HCURSOR GetCursorHandle(MOUSECURSOR cursorType, HCURSOR customCursor)
{
	LPCWSTR name = IDC_ARROW;
	switch (cursorType)
	{
	case MOUSECURSOR_HAND:
		name = IDC_HAND;
		break;

	case MOUSECURSOR_TEXT:
		name = IDC_IBEAM;
		break;

	case MOUSECURSOR_HELP:
		name = IDC_HELP;
		break;

	case MOUSECURSOR_BUSY:
		name = IDC_APPSTARTING;
		break;

	case MOUSECURSOR_CROSS:
		name = IDC_CROSS;
		break;

	case MOUSECURSOR_PEN:
		name = MAKEINTRESOURCE(32631);
		break;

	case MOUSECURSOR_NO:
		name = IDC_NO;
		break;

	case MOUSECURSOR_SIZE_ALL:
		name = IDC_SIZEALL;
		break;

	case MOUSECURSOR_SIZE_NESW:
		name = IDC_SIZENESW;
		break;

	case MOUSECURSOR_SIZE_NS:
		name = IDC_SIZENS;
		break;

	case MOUSECURSOR_SIZE_NWSE:
		name = IDC_SIZENWSE;
		break;

	case MOUSECURSOR_SIZE_WE:
		name = IDC_SIZEWE;
		break;

	case MOUSECURSOR_UPARROW:
		name = IDC_UPARROW;
		break;

	case MOUSECURSOR_WAIT:
		name = IDC_WAIT;
		break;

	case MOUSECURSOR_CUSTOM:
		{
			if (customCursor)
			{
				return customCursor;
			}
		}
		break;
	}

	return LoadCursor(nullptr, name);
}

#endif  // _WIN32

}  // namespace

const struct { IniOptionID option; MOUSEACTION type; } g_MouseActionTable[] =
{
	{ IniNameRegistry::InternOption<"LeftMouseUpAction">(), MOUSE_LMB_UP },
	{ IniNameRegistry::InternOption<"LeftMouseDownAction">(), MOUSE_LMB_DOWN },
	{ IniNameRegistry::InternOption<"LeftMouseDoubleClickAction">(), MOUSE_LMB_DBLCLK },
	{ IniNameRegistry::InternOption<"MiddleMouseUpAction">(), MOUSE_MMB_UP },
	{ IniNameRegistry::InternOption<"MiddleMouseDownAction">(), MOUSE_MMB_DOWN },
	{ IniNameRegistry::InternOption<"MiddleMouseDoubleClickAction">(), MOUSE_MMB_DBLCLK },
	{ IniNameRegistry::InternOption<"RightMouseUpAction">(), MOUSE_RMB_UP },
	{ IniNameRegistry::InternOption<"RightMouseDownAction">(), MOUSE_RMB_DOWN },
	{ IniNameRegistry::InternOption<"RightMouseDoubleClickAction">(), MOUSE_RMB_DBLCLK },
	{ IniNameRegistry::InternOption<"X1MouseUpAction">(), MOUSE_X1MB_UP },
	{ IniNameRegistry::InternOption<"X1MouseDownAction">(), MOUSE_X1MB_DOWN },
	{ IniNameRegistry::InternOption<"X1MouseDoubleClickAction">(), MOUSE_X1MB_DBLCLK },
	{ IniNameRegistry::InternOption<"X2MouseUpAction">(), MOUSE_X2MB_UP },
	{ IniNameRegistry::InternOption<"X2MouseDownAction">(), MOUSE_X2MB_DOWN },
	{ IniNameRegistry::InternOption<"X2MouseDoubleClickAction">(), MOUSE_X2MB_DBLCLK },
	{ IniNameRegistry::InternOption<"MouseScrollUpAction">(), MOUSE_MW_UP },
	{ IniNameRegistry::InternOption<"MouseScrollDownAction">(), MOUSE_MW_DOWN },
	{ IniNameRegistry::InternOption<"MouseScrollLeftAction">(), MOUSE_MW_LEFT },
	{ IniNameRegistry::InternOption<"MouseScrollRightAction">(), MOUSE_MW_RIGHT },
	{ IniNameRegistry::InternOption<"MouseOverAction">(), MOUSE_OVER },
	{ IniNameRegistry::InternOption<"MouseLeaveAction">(), MOUSE_LEAVE },
};

IniOptionID OptionForMouseActionType(MOUSEACTION type)
{
	for (const auto& entry : g_MouseActionTable)
	{
		if (entry.type == type) return entry.option;
	}
	return {};
}

Mouse::Mouse(Skin* skin, Meter* meter) : m_Skin(skin), m_Meter(meter),
	m_CursorType(MOUSECURSOR_HAND),
#ifdef _WIN32
	m_CustomCursor(),
#endif  // _WIN32
	m_CursorState(true),
	m_MouseActionTypes(0)
{
}

Mouse::~Mouse()
{
	DestroyCustomCursor();
}

void Mouse::ReadOptions(ConfigParser& parser, ConfigParser::OptionReader& reader, bool isSkinLevel)
{
	DestroyCustomCursor();

	m_MouseActionTypes = 0;
	for (auto& mouseAction : m_MouseActions)
	{
		m_MouseActionTypes |= mouseAction.type;
		reader.ReadActionString(mouseAction.action, OptionForMouseActionType(mouseAction.type));
	}

	for (auto& entry : g_MouseActionTable)
	{
		if (m_MouseActionTypes & entry.type) continue;

		const UString& action = reader.ReadActionString(entry.option);
		if (reader.GetLastDefaultUsed()) continue;

		m_MouseActionTypes |= entry.type;
		auto& mouseAction = m_MouseActions.emplace_back();
		mouseAction.type = entry.type;
		mouseAction.action = action;
	}

#ifdef _WIN32
	if (HasScrollAction())
	{
		m_Skin->SetHasMouseScrollAction();
	}

#endif  // _WIN32

	const bool defaultState = isSkinLevel ? true : m_Skin->GetMouse().GetCursorState();
	m_CursorState = reader.ReadBool<"MouseActionCursor">(defaultState);

	const WCHAR* defaultMouseCursor = isSkinLevel ? USTR("HAND") : USTR("");
	const WCHAR* mouseCursor = reader.ReadString<"MouseActionCursorName">(defaultMouseCursor).c_str();

	auto inheritSkinDefault = [&]()
	{
		// Inherit from [Rainmeter].
		m_CursorType = m_Skin->GetMouse().GetCursorType();
		if (m_CursorType == MOUSECURSOR_CUSTOM)
		{
			const auto rainmeterID = IniNameRegistry::InternSection<"Rainmeter">();
			auto rainmeterScope = parser.GetOptionReader(USTR("Rainmeter"), rainmeterID);
			mouseCursor = rainmeterScope.ReadString<"MouseActionCursorName">(USTR("")).c_str();
		}
	};

	if (UStringView(mouseCursor).find(USTR('.')) != UStringView::npos)
	{
		m_CursorType = MOUSECURSOR_CUSTOM;
	}
	else
	{
		m_CursorType = reader.ReadEnum<"MouseActionCursorName">(MOUSECURSOR_CUSTOM, g_Cursors);
		if (m_CursorType == MOUSECURSOR_CUSTOM)
		{
			if (isSkinLevel && reader.GetLastDefaultUsed())
			{
				m_CursorType = MOUSECURSOR_HAND;
			}
			else
			{
				inheritSkinDefault();
			}
		}
	}

#ifdef _WIN32
	if (m_CursorType == MOUSECURSOR_CUSTOM)
	{
		UString cursorPath = m_Skin->GetResourcesPath();
		cursorPath += USTR("Cursors\\");
		cursorPath += mouseCursor;
		m_CustomCursor = LoadCursorFromFile(cursorPath.c_str());
		if (!m_CustomCursor)
		{
			m_CursorType = MOUSECURSOR_ARROW;
			LogErrorF(m_Skin, USTR("Invalid cursor: %s"), cursorPath.c_str());
		}
	}
#endif  // _WIN32
}

#ifdef _WIN32
HCURSOR Mouse::GetCursor(bool isButton) const
{
	if (!isButton)
	{
		// Disabled non-button mouse actions should use the default "arrow" pointer
		bool getCursor = false;

		for (const auto& mouseAction : m_MouseActions)
		{
			if ((mouseAction.type & MOUSEACTION_BUTTON) == 0) continue;

			if (mouseAction.state == MOUSEACTION_ENABLED && !mouseAction.action.empty())
			{
				getCursor = true;
				break;
			}
		}

		if (!getCursor)
		{
			return LoadCursor(nullptr, IDC_ARROW);
		}
	}

	return GetCursorHandle(m_CursorType, m_CustomCursor);
}

#endif  // _WIN32

void Mouse::DestroyCustomCursor()
{
#ifdef _WIN32
	if (m_CustomCursor)
	{
		DestroyCursor(m_CustomCursor);
		m_CustomCursor = nullptr;
	}
#endif  // _WIN32
}

void Mouse::ReplaceMouseVariables(UString& result) const
{
	// Check for new-style variables: [$MOUSEX]
	m_Skin->GetParser().ExpandSectionVariables(result, VariableExpandMode::DollarMouseOnly, m_Meter);

	// Check for old-style variables: $MOUSEX$
	size_t start = 0, end;
	bool loop = true;

	do
	{
		start = result.find(USTR('$'), start);
		if (start != UString::npos)
		{
			size_t si = start + 1;
			end = result.find(USTR('$'), si);
			if (end != UString::npos)
			{
				size_t ei = end - 1;
				if (si != ei && result[si] == USTR('*') && result[ei] == USTR('*'))
				{
					result.erase(ei, 1);
					result.erase(si, 1);
					start = ei;
				}
				else
				{
					UString strVariable = result.substr(si, end - si);
					UString value = m_Skin->GetParser().GetDollarMouseVariable(strVariable, m_Meter);
					if (!value.empty())
					{
						// Variable found, replace it with the value
						result.replace(start, end - start + 1, value);
						start += value.length();
					}
					else
					{
						start = end;
					}
				}
			}
			else
			{
				loop = false;
			}
		}
		else
		{
			loop = false;
		}
	}
	while (loop);
}

void Mouse::DisableMouseAction(const UString& options)
{
	const auto types = OptionStringToMouseActions(options);
	for (auto& mouseAction : m_MouseActions)
	{
		if ((types & mouseAction.type) == 0) continue;
		mouseAction.previousState = MOUSEACTION_DISABLED;
		mouseAction.state = MOUSEACTION_DISABLED;
	}
}

void Mouse::ClearMouseAction(const UString& options)
{
	const auto types = OptionStringToMouseActions(options);
	for (auto& mouseAction : m_MouseActions)
	{
		if ((types & mouseAction.type) == 0) continue;
		mouseAction.previousState = MOUSEACTION_CLEARED;
		mouseAction.state = MOUSEACTION_CLEARED;
	}
}

void Mouse::EnableMouseAction(const UString& options)
{
	const auto types = OptionStringToMouseActions(options);
	for (auto& mouseAction : m_MouseActions)
	{
		if ((types & mouseAction.type) == 0) continue;
		mouseAction.state = MOUSEACTION_ENABLED;
	}
}

void Mouse::ToggleMouseAction(const UString& options)
{
	const auto types = OptionStringToMouseActions(options);
	for (auto& mouseAction : m_MouseActions)
	{
		if ((types & mouseAction.type) == 0) continue;
		const bool alreadyEnabled = mouseAction.state == MOUSEACTION_ENABLED;
		mouseAction.state = alreadyEnabled ? mouseAction.previousState : MOUSEACTION_ENABLED;
	}
}

bool Mouse::GetActionCommand(MOUSEACTION type, UString& command) const
{
	const auto* mouseAction = GetMouseActionForType(type);
	if (mouseAction && mouseAction->state == MOUSEACTION_ENABLED)
	{
		command = mouseAction->action;
		ReplaceMouseVariables(command);
		return true;
	}

	return false;
}

bool Mouse::HasAction(uint32_t types, bool enabledOnly) const
{
	if ((m_MouseActionTypes & types) == 0) return false;

	for (const auto& mouseAction : m_MouseActions)
	{
		// A disabled action still counts as an action unless the caller wants only the
		// enabled ones, since it can be enabled again later.
		const bool stateMatches = enabledOnly ?
			mouseAction.state == MOUSEACTION_ENABLED :
			mouseAction.state != MOUSEACTION_CLEARED;

		if ((types & mouseAction.type) != 0 && stateMatches && !mouseAction.action.empty())
		{
			return true;
		}
	}

	return false;
}

const UString& Mouse::GetAction(MOUSEACTION action) const
{
	static const UString disabled = USTR("[]");
	static const UString empty = USTR("");

	const auto* mouseAction = GetMouseActionForType(action);
	if (!mouseAction) return empty;

	return
		mouseAction->state == MOUSEACTION_ENABLED ? mouseAction->action :
		mouseAction->state == MOUSEACTION_DISABLED ? disabled :
		empty;
}

const MouseAction* Mouse::GetMouseActionForType(MOUSEACTION type) const
{
	if ((m_MouseActionTypes & type) == 0) return nullptr;

	for (auto& mouseAction : m_MouseActions)
	{
		if (mouseAction.type == type) return &mouseAction;
	}

	return nullptr;
}

MOUSEACTION Mouse::OptionStringToMouseActions(const UString& options) const
{
	if (options == USTR("*")) return MOUSEACTION_ALL;

	uint32_t result = 0;
	bool invalid = false;
	StringParser::ForEachToken(options, USTR('|'), [&](UStringView action)
	{
		if (invalid) return;

		bool found = false;
		const auto option = IniNameRegistry::FindOption(action);
		for (auto& entry : g_MouseActionTable)
		{
			if (option && *option == entry.option)
			{
				found = true;
				result |= entry.type;
				break;
			}
		}

		if (!found)
		{
			LogErrorF(m_Meter, USTR("Invalid action: %ls"), UString(action).c_str());
			invalid = true;
		}
	});

	return invalid ? MOUSEACTION_NONE : (MOUSEACTION)result;
}

MOUSECURSOR Mouse::GetCursorTypeFromName(Skin* skin, UStringView cursorName)
{
	for (const auto& entry : g_Cursors)
	{
		if (StringUtil::EqualsIgnoreCase(cursorName, entry.name))
		{
			return entry.value;
		}
	}

	LogErrorF(skin, USTR("Invalid cursor: %ls"), UString(cursorName).c_str());
	return MOUSECURSOR_ARROW;
}

#ifdef _WIN32
HCURSOR Mouse::GetSystemCursor(MOUSECURSOR cursorType)
{
	return GetCursorHandle(cursorType, nullptr);
}
#endif  // _WIN32
