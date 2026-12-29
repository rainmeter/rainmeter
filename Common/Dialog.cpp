// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "DpiUtil.h"
#include "Dialog.h"
#include "WindowsTheme.h"
#include "../Version.h"

namespace {

constexpr WORD g_MenuArrowDown = 0x0010;  // Undocumented DrawFrameControl flag.

HBITMAP CreateMenuArrowMask(HDC dc, int size)
{
	HDC maskDc = CreateCompatibleDC(dc);
	if (!maskDc) return nullptr;

	HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);
	if (mask)
	{
		HGDIOBJ oldBitmap = SelectObject(maskDc, mask);
		RECT rect = { 0, 0, size, size };
		FillRect(maskDc, &rect, (HBRUSH)GetStockObject(WHITE_BRUSH));
		const BOOL drawn = DrawFrameControl(maskDc, &rect, DFC_MENU, DFCS_TRANSPARENT | g_MenuArrowDown);
		SelectObject(maskDc, oldBitmap);
		if (!drawn)
		{
			DeleteObject(mask);
			mask = nullptr;
		}
	}

	DeleteDC(maskDc);
	return mask;
}

HBITMAP GetMenuArrowMask(HDC dc, int size)
{
	struct MaskCache
	{
		HBITMAP mask = nullptr;
		int arrowSize = 0;

		~MaskCache()
		{
			if (mask) DeleteObject(mask);
		}
	};

	static MaskCache cache;
	if (cache.mask && cache.arrowSize == size) return cache.mask;

	HBITMAP mask = CreateMenuArrowMask(dc, size);
	if (cache.mask) DeleteObject(cache.mask);
	cache.mask = mask;
	cache.arrowSize = size;
	return mask;
}

bool IsResizable(HWND window)
{
	return (GetWindowLongPtr(window, GWL_STYLE) & WS_THICKFRAME) != 0;
}

}  // namespace

HWND Dialog::c_ActiveDialogWindow = nullptr;
HACCEL Dialog::c_Accelerator = nullptr;
HHOOK Dialog::c_PopupMenuFilterHook = nullptr;

//
// BaseDialog
//

BaseDialog::BaseDialog() :
	m_Window(),
	m_Dpi(USER_DEFAULT_SCREEN_DPI),
	m_DesignSize()
{
}

void BaseDialog::Show(const WCHAR* title, short x, short y, short w, short h, DWORD style, DWORD exStyle, HWND parent, bool modeless)
{
	if (m_Window)
	{
		ShowWindow(m_Window, SW_SHOWNORMAL);
		SetForegroundWindow(m_Window);
		return;
	}

	m_DesignSize = { w, h };

	const WCHAR* font = L"MS Shell Dlg 2";
	const size_t titleSize = (wcslen(title) + 1) * sizeof(WCHAR);
	const size_t fontSize = (wcslen(font) + 1) * sizeof(WCHAR);

	const size_t dataSize = sizeof(DLGTEMPLATE) +
		sizeof(WCHAR) + // Menu array.
		sizeof(WCHAR) + // Class array.
		titleSize + // Title array.
		sizeof(WORD) + // Font point size.
		fontSize; // Font array.

	DLGTEMPLATE* dt = (DLGTEMPLATE*)new BYTE[dataSize];
	dt->style = style | DS_SHELLFONT | (modeless ? 0 : WS_VISIBLE);
	dt->dwExtendedStyle = exStyle;
	dt->cdit = 0;
	dt->x = x;
	dt->y = y;
	dt->cx = w;
	dt->cy = h;

	BYTE* dtExtra = (BYTE*)dt + sizeof(DLGTEMPLATE);

	// Menu array.
	*(WCHAR*)dtExtra = L'\0';
	dtExtra += sizeof(WCHAR);

	// Class array.
	*(WCHAR*)dtExtra = L'\0';
	dtExtra += sizeof(WCHAR);

	// Title array.
	memcpy(dtExtra, title, titleSize);
	dtExtra += titleSize;

	// Font point size.
	*(WORD*)dtExtra = 8;
	dtExtra += sizeof(WORD);

	// Font array.
	memcpy(dtExtra, font, fontSize);

	if (modeless)
	{
		CreateDialogIndirectParam(nullptr, dt, parent, InitialDlgProc, (LPARAM)this);
	}
	else
	{
		DialogBoxIndirectParam(nullptr, dt, parent, InitialDlgProc, (LPARAM)this);
	}

	delete [] dt;
	dt = nullptr;
}

void BaseDialog::CreateControls(const Control* cts, UINT ctCount, ControlTemplate::GetStringFunc getString)
{
	m_ControlTemplate.Initialize(cts, ctCount, m_Window, m_DesignSize, m_Dpi, getString);
	WindowsTheme::ApplyToWindow(m_Window);
}

void BaseDialog::RelayoutControls()
{
	m_ControlTemplate.Relayout(m_Dpi);
}

INT_PTR CALLBACK BaseDialog::InitialDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (uMsg == WM_INITDIALOG)
	{
		BaseDialog* dialog = (BaseDialog*)lParam;
		dialog->m_Window = hWnd;
		SetWindowLongPtr(hWnd, DWLP_USER, (LONG_PTR)dialog);
		SetWindowLongPtr(hWnd, DWLP_DLGPROC, (LONG_PTR)MainDlgProc);

		const INT_PTR result = dialog->HandleMessage(uMsg, wParam, lParam);
		dialog->HandleInitDialog();
		WindowsTheme::ApplyToWindow(hWnd);
		return result;
	}

	return FALSE;
}

INT_PTR CALLBACK BaseDialog::MainDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	BaseDialog* dialog = (BaseDialog*)GetWindowLongPtr(hWnd, DWLP_USER);
	return dialog->HandleMessage(uMsg, wParam, lParam);
}

//
// Dialog
//

Dialog::Dialog() : BaseDialog(),
	m_WindowPlacement(nullptr),
	m_TabControl()
{
}

Dialog::Dialog(WINDOWPLACEMENT* placement) : BaseDialog(),
	m_WindowPlacement(placement),
	m_TabControl()
{
}

Dialog::~Dialog()
{
	if (m_Window) DestroyWindow(m_Window);
	if (m_SmallIcon) DestroyIcon(m_SmallIcon);
	if (m_LargeIcon) DestroyIcon(m_LargeIcon);
}

void Dialog::SetWindowIcons(HICON smallIcon, HICON largeIcon)
{
	SendMessage(m_Window, WM_SETICON, ICON_SMALL, (LPARAM)smallIcon);
	SendMessage(m_Window, WM_SETICON, ICON_BIG, (LPARAM)largeIcon);

	if (m_SmallIcon) DestroyIcon(m_SmallIcon);
	if (m_LargeIcon) DestroyIcon(m_LargeIcon);
	m_SmallIcon = smallIcon;
	m_LargeIcon = largeIcon;
}

void Dialog::ShowDialogWindow(const WCHAR* title, short x, short y, short w, short h, DWORD style, DWORD exStyle, HWND parent, bool modeless)
{
	const bool existingWindow = m_Window != nullptr;

#ifdef UNOFFICIAL_BUILD
	const std::wstring unofficialTitle = std::wstring(title) + L" - UNOFFICIAL BUILD";
	title = unofficialTitle.c_str();
#endif

	Show(title, x, y, w, h, style, exStyle, parent, modeless);

	if (!existingWindow && modeless && m_Window)
	{
		int showCmd = SW_SHOWNORMAL;
		if (m_WindowPlacement && m_WindowPlacement->length > 0)
		{
			WINDOWPLACEMENT wp = *m_WindowPlacement;
			if (wp.showCmd == SW_SHOWMINIMIZED)
			{
				wp.showCmd = SW_SHOWNORMAL;
			}
			showCmd = (int)wp.showCmd;

			// Position the window before sizing it, so that the DPI of the monitor it lands on is
			// known. It stays hidden until both have been applied.
			wp.showCmd = SW_HIDE;
			SetWindowPlacement(m_Window, &wp);

			const UINT dpi = GetDpiForWindow(m_Window);
			if (dpi != m_Dpi)
			{
				m_Dpi = dpi;
				Relayout();
			}

			// Only a dialog the user can resize has a size worth restoring, and the stored one is at
			// 96 DPI. The rest follow their design.
			SIZE size = GetWindowSizeForDesignSize(m_DesignSize);
			if (IsResizable(m_Window))
			{
				size.cx = MulDiv(wp.rcNormalPosition.right - wp.rcNormalPosition.left, (int)m_Dpi, USER_DEFAULT_SCREEN_DPI);
				size.cy = MulDiv(wp.rcNormalPosition.bottom - wp.rcNormalPosition.top, (int)m_Dpi, USER_DEFAULT_SCREEN_DPI);
			}

			wp.rcNormalPosition.right = wp.rcNormalPosition.left + size.cx;
			wp.rcNormalPosition.bottom = wp.rcNormalPosition.top + size.cy;
			SetWindowPlacement(m_Window, &wp);
		}

		ShowWindow(m_Window, showCmd);
		SetForegroundWindow(m_Window);
	}
}

INT_PTR Dialog::HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg)
	{
	case WM_INITDIALOG:
		{
			// Automatic dialog scaling on Windows 10 Creators Update and later does not work for us
			// because it only works with dialogs that have immediate children. We have tabs so it will
			// not work for us.
			typedef BOOL (WINAPI* SetDialogDpiChangeBehaviorProc)(HWND, DIALOG_DPI_CHANGE_BEHAVIORS, DIALOG_DPI_CHANGE_BEHAVIORS);
			static auto s_SetDialogDpiChangeBehavior = (SetDialogDpiChangeBehaviorProc)GetProcAddress(GetModuleHandle(L"user32"), "SetDialogDpiChangeBehavior");
			if (s_SetDialogDpiChangeBehavior)
			{
				s_SetDialogDpiChangeBehavior(m_Window, DDC_DISABLE_ALL, DDC_DISABLE_ALL);
			}

			m_Dpi = GetDpiForWindow(m_Window);
		}
		break;

	case WM_DPICHANGED:
		return HandleDpiChanged(wParam, lParam);

	case WM_NOTIFY:
		{
			LPNMHDR nm = (LPNMHDR)lParam;
			if (nm->hwndFrom == m_TabControl && nm->code == TCN_SELCHANGE)
			{
				ActivateTab();
				return TRUE;
			}
		}
		break;

	case WM_ACTIVATE:
		c_ActiveDialogWindow = wParam ? m_Window : nullptr;
		break;

	case WM_CLOSE:
		if (m_WindowPlacement)
		{
			m_WindowPlacement->length = sizeof(WINDOWPLACEMENT);
			GetWindowPlacement(m_Window, m_WindowPlacement);

			// Store the size at 96 DPI so that it can be restored onto a monitor with a different
			// one. The position is a screen location and is kept as it is.
			RECT& rect = m_WindowPlacement->rcNormalPosition;
			rect.right = rect.left + MulDiv(rect.right - rect.left, USER_DEFAULT_SCREEN_DPI, (int)m_Dpi);
			rect.bottom = rect.top + MulDiv(rect.bottom - rect.top, USER_DEFAULT_SCREEN_DPI, (int)m_Dpi);
		}
		break;
	}

	return FALSE;
}

void Dialog::HandleInitDialog()
{
	// The dialog manager sized the window with the base units of the DPI it was created at, which is
	// not necessarily the DPI of the monitor it ended up on.
	RECT windowRect;
	GetWindowRect(m_Window, &windowRect);
	if (ResizeToDesignSize(windowRect)) Relayout();
}

void Dialog::AddTab(WORD controlId, Tab& tab, const WCHAR* text)
{
	HWND tabControl = GetControl(controlId);
	if (!m_TabControl)
	{
		m_TabControl = tabControl;
	}
	else
	{
		assert(m_TabControl == tabControl);
	}

	AddPage(tab);
	m_Tabs.push_back(&tab);

	TCITEM tci = { 0 };
	tci.mask = TCIF_TEXT;
	tci.pszText = (WCHAR*)text;
	TabCtrl_InsertItem(m_TabControl, (int)m_Tabs.size() - 1, &tci);
}

void Dialog::AddPage(Tab& tab)
{
	tab.SetParentDesignSize(m_DesignSize);
	tab.Create(m_Window);
	m_Pages.push_back(&tab);
}

void Dialog::SelectTab(int index)
{
	assert(index >= 0 && index < (int)m_Tabs.size());
	TabCtrl_SetCurSel(m_TabControl, index);
	ActivateTab();
}

Dialog::Tab& Dialog::GetActiveTab()
{
	int index = TabCtrl_GetCurSel(m_TabControl);
	assert(index >= 0 && index < (int)m_Tabs.size());
	return *m_Tabs[index];
}

void Dialog::ActivateTab()
{
	for (auto* tab : m_Tabs)
	{
		EnableWindow(tab->GetWindow(), FALSE);
	}

	GetActiveTab().Activate();
}

void Dialog::Relayout()
{
	RelayoutControls();

	for (auto* tab : m_Pages)
	{
		if (!tab->GetWindow()) continue;

		tab->UpdateDpi(m_Dpi);

		RECT rect = tab->GetLayoutRect(m_Dpi);
		const int width = rect.right - rect.left;
		const int height = rect.bottom - rect.top;
		SetWindowPos(tab->GetWindow(), nullptr, rect.left, rect.top, width, height, SWP_NOACTIVATE | SWP_NOZORDER);
		tab->Relayout(width, height);
	}
}

INT_PTR Dialog::HandleDpiChanged(WPARAM wParam, LPARAM lParam)
{
	m_Dpi = LOWORD(wParam);

	const RECT* suggested = (const RECT*)lParam;
	if (IsResizable(m_Window) || IsZoomed(m_Window))
	{
		// Keep whatever size the window has and let the contents stretch to it.
		const int w = suggested->right - suggested->left;
		const int h = suggested->bottom - suggested->top;
		SetWindowPos(m_Window, nullptr, suggested->left, suggested->top, w, h, SWP_NOACTIVATE | SWP_NOZORDER);
	}
	else
	{
		// The suggested rect is a plain scale of the old window rect, which drifts from the size the
		// contents need once the non-client area and the font metrics round to the new DPI.
		ResizeToDesignSize(*suggested);
	}

	Relayout();

	for (auto* tab : m_Pages)
	{
		if (tab->IsInitialized()) tab->HandleDpiChange();
	}

	HandleDpiChange();

	RedrawWindow(m_Window, nullptr, nullptr, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);
	return TRUE;
}

SIZE Dialog::GetWindowSizeForDesignSize(const SIZE& designSize) const
{
	const SIZE size = DpiUtil::MapDialogUnits(designSize, m_Dpi);
	RECT rect = { 0, 0, size.cx, size.cy };
	const DWORD style = (DWORD)GetWindowLongPtr(m_Window, GWL_STYLE);
	const DWORD exStyle = (DWORD)GetWindowLongPtr(m_Window, GWL_EXSTYLE);
	AdjustWindowRectExForDpi(&rect, style, FALSE, exStyle, m_Dpi);
	return { rect.right - rect.left, rect.bottom - rect.top };
}

bool Dialog::ResizeToDesignSize(const RECT& bounds)
{
	const SIZE size = GetWindowSizeForDesignSize(m_DesignSize);

	// Stay centered within the given bounds so that DS_CENTER and the position suggested on a DPI
	// change are both preserved.
	const int x = bounds.left + ((bounds.right - bounds.left) - size.cx) / 2;
	const int y = bounds.top + ((bounds.bottom - bounds.top) - size.cy) / 2;

	RECT current;
	GetWindowRect(m_Window, &current);
	if (x == current.left && y == current.top && size.cx == current.right - current.left && size.cy == current.bottom - current.top) return false;

	SetWindowPos(m_Window, nullptr, x, y, size.cx, size.cy, SWP_NOACTIVATE | SWP_NOZORDER);
	return true;
}

bool Dialog::HandleMessage(MSG& msg)
{
	if (c_ActiveDialogWindow)
	{
		if (c_Accelerator)
		{
			HWND acceleratorWindow = msg.hwnd;
			while (acceleratorWindow)
			{
				HWND parent = GetParent(acceleratorWindow);
				if (parent == c_ActiveDialogWindow) break;
				acceleratorWindow = parent;
			}

			if (acceleratorWindow && IsWindowEnabled(acceleratorWindow) &&
				TranslateAccelerator(acceleratorWindow, c_Accelerator, &msg))
			{
				return true;
			}
		}

		if (IsDialogMessage(c_ActiveDialogWindow, &msg))
		{
			return true;
		}
	}

	return false;
}

// Subclass button control to draw arrow on the right.
void Dialog::SetMenuButton(HWND button)
{
	SetWindowSubclass(button, MenuButtonProc, 0, 0);
}

void Dialog::DrawMenuButtonArrow(HWND hWnd, HDC dc)
{
	DWORD_PTR data;
	if (!GetWindowSubclass(hWnd, MenuButtonProc, 0, &data)) return;

	RECT buttonRect;
	GetClientRect(hWnd, &buttonRect);
	const UINT dpi = GetDpiForWindow(hWnd);
	const int arrowOffset = MulDiv(18, (int)dpi, 96);
	const int arrowTop = MulDiv(4, (int)dpi, 96);
	const int arrowSize = MulDiv(14, (int)dpi, 96);
	int arrowX = buttonRect.right - arrowOffset;
	int arrowY = buttonRect.top + arrowTop;
	RECT arrowRect = { arrowX, arrowY, arrowX + arrowSize, arrowY + arrowSize };

	DWORD drawFlags = DFCS_TRANSPARENT | g_MenuArrowDown | (IsWindowEnabled(hWnd) ? 0 : DFCS_INACTIVE);
	if (WindowsTheme::IsUsingDarkMode())
	{
		HBITMAP mask = GetMenuArrowMask(dc, arrowSize);
		HBRUSH brush = CreateSolidBrush(IsWindowEnabled(hWnd) ? WindowsTheme::GetTextColor() : WindowsTheme::GetDisabledTextColor());
		if (mask && brush)
		{
			HGDIOBJ oldBrush = SelectObject(dc, brush);

			// Keep the destination for white mask pixels and apply the tint for black arrow pixels.
			const DWORD destinationCopy = 0x00AA0029;
			MaskBlt(dc, arrowX, arrowY, arrowSize, arrowSize, dc, arrowX, arrowY, mask, 0, 0, MAKEROP4(destinationCopy, PATCOPY));
			SelectObject(dc, oldBrush);
		}

		if (brush) DeleteObject(brush);
	}
	else
	{
		DrawFrameControl(dc, &arrowRect, DFC_MENU, drawFlags);
	}
}

LRESULT CALLBACK Dialog::MenuButtonProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
{
	LRESULT result = DefSubclassProc(hWnd, uMsg, wParam, lParam);

	switch (uMsg)
	{
	case WM_PAINT:
		if (!WindowsTheme::IsUsingDarkMode())
		{
			HDC dc = GetDC(hWnd);
			DrawMenuButtonArrow(hWnd, dc);
			ReleaseDC(hWnd, dc);
		}

		break;

	case WM_GETTEXT:
		{
			// Append 3 spaces to the button text to move text to the left so
			// that it looks better with BS_CENTER.
			WCHAR* str = (WCHAR*)lParam + result;
			str[0] = str[1] = str[2] = L' ';
			str[3] = '\0';
			result += 3;
		}
		break;

	case WM_GETTEXTLENGTH:
		result += 3;
		break;

	case WM_NCDESTROY:
		RemoveWindowSubclass(hWnd, MenuButtonProc, uIdSubclass);
		break;
	}

	return result;
}

UINT Dialog::ShowMenuButtonPopupMenu(HMENU menu, HWND button, HWND window, UINT extraFlags)
{
	assert(!c_PopupMenuFilterHook);

	RECT rect;
	if (!GetWindowRect(button, &rect)) return 0;

	const auto rtl = (GetWindowLongPtr(window, GWL_EXSTYLE) & WS_EX_LAYOUTRTL);
	LONG x = rtl ? rect.right : rect.left;
	LONG y = rect.bottom - 1;

	const HMONITOR monitor = MonitorFromRect(&rect, MONITOR_DEFAULTTONEAREST);
	MONITORINFO info = { sizeof(MONITORINFO) };
	if (GetMonitorInfo(monitor, &info))
	{
		// The button's corner may be on a different monitor from most of the button.
		x = std::clamp(x, info.rcMonitor.left, info.rcMonitor.right - 1);
		y = std::clamp(y, info.rcMonitor.top, info.rcMonitor.bottom - 1);
	}

	const auto popupMenuFilter = [](int nCode, WPARAM wParam, LPARAM lParam) -> LRESULT
	{
		const auto* msg = (const MSG*)lParam;
		if (nCode == MSGF_MENU && msg->message == WM_LBUTTONDOWN)
		{
			const auto popupMenuClass = MAKEINTATOM(0x8000);
			HWND menuWindow = nullptr;
			while ((menuWindow = FindWindowEx(nullptr, menuWindow, popupMenuClass, nullptr)) != nullptr)
			{
				RECT rect;
				if (GetWindowThreadProcessId(menuWindow, nullptr) == GetCurrentThreadId() &&
					GetWindowRect(menuWindow, &rect) &&
					PtInRect(&rect, msg->pt))
				{
					return CallNextHookEx(c_PopupMenuFilterHook, nCode, wParam, lParam);
				}
			}

			// Dismiss the popup and consume the outside click.
			EndMenu();
			return 1;
		}

		return CallNextHookEx(c_PopupMenuFilterHook, nCode, wParam, lParam);
	};
	c_PopupMenuFilterHook = SetWindowsHookEx(WH_MSGFILTER, popupMenuFilter, nullptr, GetCurrentThreadId());

	const UINT flags = TPM_RIGHTBUTTON | TPM_LEFTALIGN | extraFlags;
	const UINT result = ::TrackPopupMenu(menu, flags, x, y, 0, window, nullptr);
	if (c_PopupMenuFilterHook)
	{
		UnhookWindowsHookEx(c_PopupMenuFilterHook);
		c_PopupMenuFilterHook = nullptr;
	}
	return result;
}

//
// Tab
//

Dialog::Tab::Tab() : BaseDialog(),
	m_Initialized(false),
	m_DesignOffset(),
	m_ParentDesignSize()
{
}

void Dialog::Tab::CreateTabWindow(short x, short y, short w, short h, HWND parent)
{
	m_Dpi = GetDpiForWindow(parent);

	const DWORD style = DS_CONTROL | WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS;
	const DWORD exStyle = WS_EX_CONTROLPARENT;
	Show(L"", x, y, w, h, style, exStyle, parent, true);
	if (!m_Window) return;

	m_DesignOffset = { x, y };

	const RECT r = GetLayoutRect(m_Dpi);
	SetWindowPos(m_Window, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOACTIVATE | SWP_NOZORDER);

	WindowsTheme::EnableDialogTexture(m_Window, true);
}

RECT Dialog::Tab::GetLayoutRect(UINT dpi)
{
	const SIZE offset = DpiUtil::MapDialogUnits(m_DesignOffset, dpi);
	const SIZE designSize = DpiUtil::MapDialogUnits(m_DesignSize, dpi);
	const SIZE parentDesignSize = DpiUtil::MapDialogUnits(m_ParentDesignSize, dpi);

	// The tab is its design size plus however much the parent has grown, so that it grows with the
	// parent while staying exactly as large as the controls were laid out for. Subtracting a mapped
	// margin instead would round away a pixel and clip the controls at the right and bottom edges.
	RECT rect;
	GetClientRect(GetParent(m_Window), &rect);
	rect.right = offset.cx + designSize.cx + (rect.right - parentDesignSize.cx);
	rect.bottom = offset.cy + designSize.cy + (rect.bottom - parentDesignSize.cy);
	rect.left = offset.cx;
	rect.top = offset.cy;
	return rect;
}

Dialog::Tab::~Tab()
{
	if (m_Window) DestroyWindow(m_Window);
}

void Dialog::Tab::Activate()
{
	if (!m_Initialized)
	{
		Initialize();
		WindowsTheme::ApplyToWindow(m_Window);
	}

	EnableWindow(m_Window, TRUE);
	BringWindowToTop(m_Window);
}
