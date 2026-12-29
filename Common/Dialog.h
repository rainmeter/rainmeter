// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <Windows.h>
#include "ControlTemplate.h"

// Shared base class for Dialog and Tab.
class BaseDialog
{
public:
	HWND GetControl(WORD id) { return GetDlgItem(m_Window, id); }

protected:
	BaseDialog();
	virtual ~BaseDialog() {}

	void Show(const WCHAR* title, short x, short y, short w, short h, DWORD style, DWORD exStyle, HWND parent, bool modeless);

	void CreateControls(const Control* cts, UINT ctCount, ControlTemplate::GetStringFunc getString);
	void RelayoutControls();

	virtual INT_PTR HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) { return FALSE; }

	// Called once the derived dialog has handled WM_INITDIALOG and created its controls.
	virtual void HandleInitDialog() {}

	// Dialogs that draw their own list items must keep receiving NM_CUSTOMDRAW.

	HWND m_Window;
	UINT m_Dpi;
	SIZE m_DesignSize;  // Client area in dialog units.
	ControlTemplate m_ControlTemplate;

private:
	BaseDialog(const BaseDialog& r);

	static INT_PTR CALLBACK InitialDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	static INT_PTR CALLBACK MainDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
};

class Dialog : public BaseDialog
{
public:
	HWND GetWindow() { return m_Window; }

	static void Initialize(HACCEL accelerator) { c_Accelerator = accelerator; }
	static bool HandleMessage(MSG& msg);
	static void DrawMenuButtonArrow(HWND window, HDC dc);

protected:
	class Tab : public BaseDialog
	{
	public:
		HWND GetWindow() { return m_Window; }
		bool IsInitialized() { return m_Initialized; }
		virtual void Create(HWND owner) = 0;
		void Activate();
		void UpdateDpi(UINT dpi) { m_Dpi = dpi; }
		void SetParentDesignSize(const SIZE& size) { m_ParentDesignSize = size; }
		RECT GetLayoutRect(UINT dpi);

		virtual void Initialize() {}
		virtual void Relayout(int w, int h) { RelayoutControls(); }
		virtual void HandleDpiChange() {}

	protected:
		Tab();
		virtual ~Tab();

		void CreateTabWindow(short x, short y, short w, short h, HWND parent);

		bool m_Initialized;
		SIZE m_DesignOffset;  // Offset from the top left of the parent client area in dialog units.
		SIZE m_ParentDesignSize;
	};

	Dialog();
	Dialog(WINDOWPLACEMENT* placement);
	virtual ~Dialog();

	void ShowDialogWindow(const WCHAR* title, short x, short y, short w, short h, DWORD style, DWORD exStyle, HWND parent, bool modeless = true);

	SIZE GetWindowSizeForDesignSize(const SIZE& designSize) const;

	virtual INT_PTR HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam);
	virtual void HandleInitDialog();
	virtual void Relayout();
	virtual void HandleDpiChange() {}

	void AddTab(WORD controlId, Tab& tab, const WCHAR* text);
	void AddPage(Tab& tab);
	void SelectTab(int index);
	Tab& GetActiveTab();

	static void SetMenuButton(HWND button);
	static UINT ShowMenuButtonPopupMenu(HMENU menu, HWND button, HWND window, UINT extraFlags = 0);

protected:
	// The dialog takes ownership of both icons.
	void SetWindowIcons(HICON smallIcon, HICON largeIcon);

private:
	Dialog(const Dialog& r);
	void ActivateTab();

	static LRESULT CALLBACK MenuButtonProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);
	INT_PTR HandleDpiChanged(WPARAM wParam, LPARAM lParam);
	bool ResizeToDesignSize(const RECT& bounds);

	static HWND c_ActiveDialogWindow;
	static HACCEL c_Accelerator;
	static HHOOK c_PopupMenuFilterHook;

	WINDOWPLACEMENT* m_WindowPlacement;
	HWND m_TabControl;
	HICON m_SmallIcon = nullptr;
	HICON m_LargeIcon = nullptr;
	std::vector<Tab*> m_Pages;
	std::vector<Tab*> m_Tabs;
};
