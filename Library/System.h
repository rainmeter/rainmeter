// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <windows.h>
#include <optional>
#include <queue>
#include "../Common/String.h"
#include <vector>

class System
{
public:
	System(const System& other) = delete;
	System& operator=(System other) = delete;

	static void Initialize(HINSTANCE instance);
	static void Finalize();

	static void StartMouseTimer();

	static UINT GetDpiForWindow(HWND window);
	static POINT ConvertVirtualizedToPhysicalPosition(POINT point, SIZE size, UINT* dpi = nullptr);
	static POINT ConvertPhysicalToVirtualizedPosition(POINT point, HMONITOR monitorHandle);

	static bool GetShowDesktop() { return c_ShowDesktop; }

	static HWND GetWindow() { return c_Window; }
	static HWND GetBackmostTopWindow();

	static HWND GetHelperWindow() { return c_HelperWindow; }
	static void PrepareHelperWindow(HWND desktopIconsHostWindow = GetDesktopIconsHostWindow());

	static POINT GetCursorPosition();

	static bool IsFileWritable(LPCWSTR file);

	static HMODULE RmLoadLibrary(LPCWSTR lpLibFileName, DWORD* dwError = nullptr);
	static void ResetWorkingDirectory();

	static bool SendKey(WORD key);

	static void SetClipboardText(const UString& text);
	static std::optional<UString> GetClipboardText();
	static void SetWallpaper(const UString& wallpaper, const UString& style);

	static bool CopyFiles(UString from, UString to, bool bMove = false);
	static bool CopyFilesWithNoCollisions(UString from, const UString& to);
	static bool RemoveFile(const UString& file);
	static bool RemoveFolder(UString folder);

	static bool IsProcessRunningCached(const UString& lowercaseName);

private:
	static void CALLBACK MyWinEventProc(HWINEVENTHOOK hWinEventHook, DWORD event, HWND hwnd, LONG idObject, LONG idChild, DWORD dwEventThread, DWORD dwmsEventTime);
	static LRESULT CALLBACK WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

	static HWND GetDefaultShellWindow();
	static HWND GetDesktopIconsHostWindow();
	static void ChangeZPosInOrder();

	static bool CheckDesktopState(HWND desktopIconsHostWindow);
	static bool BelongToSameProcess(HWND hwndA, HWND hwndB);

	static HWND c_Window;
	static HWND c_HelperWindow;

	static HWINEVENTHOOK c_WinEventHook;

	static bool c_ShowDesktop;
	static bool c_MouseTimerActive;

	static UString c_WorkingDirectory;
};
