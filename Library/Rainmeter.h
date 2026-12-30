// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/Gfx/Types.h"
#include <windows.h>
#include <map>
#include <vector>
#include <list>
#include "../Common/String.h"
#include "CommandHandler.h"
#include "ContextMenu.h"
#include "DialogManage.h"
#include "Logger.h"
#include "Skin.h"
#include "SkinRegistry.h"
#include "../Common/WindowsTheme.h"

#define MAX_LINE_LENGTH 4096

#define APPNAME USTR("Rainmeter")
#ifdef _WIN64
#define APPBITS USTR("64-bit")
#else
#define APPBITS USTR("32-bit")
#endif
#define WIDEN2(x) L ## x
#define WIDEN(x) WIDEN2(x)
#define APPDATE WIDEN(__DATE__)

#define RAINMETER_CLASS_NAME	USTR("DummyRainWClass")
#define RAINMETER_WINDOW_NAME	USTR("Rainmeter control window")

enum
{
	WM_RAINMETER_DELAYED_REFRESH_ALL = WM_APP + 0,
	WM_RAINMETER_DELAYED_EXECUTE = WM_APP + 1,
	WM_RAINMETER_EXECUTE = WM_APP + 2,

	// Internal messages that may change at any time.
	WM_RAINMETER_HANDLE_ASYNC_TASK_RESULT = WM_APP + 100,
	WM_RAINMETER_HANDLE_EXPORT_SYNC = WM_APP + 101,
	WM_RAINMETER_HANDLE_ACTION_TIMER_EXECUTE = WM_APP + 102,
};

struct GlobalOptions
{
	double netInSpeed;
	double netOutSpeed;
};

class ConfigParser;
class TrayIcon;

class Rainmeter
{
public:
	static Rainmeter& GetInstance();

	int Initialize(LPCWSTR iniPath, LPCWSTR layout, LPCWSTR startupCommand);
	void Finalize();

	void RestartApp();

	bool IsAlreadyRunning();
	int MessagePump();

	void SetNetworkStatisticsTimer();

	ConfigParser* GetCurrentParser() { return m_CurrentParser; }
	void SetCurrentParser(ConfigParser* parser) { m_CurrentParser = parser; }

	TrayIcon* GetTrayIcon() { return m_TrayIcon; }

	bool HasSkin(const Skin* skin) const;

	Skin* GetSkin(UString folderPath);
	Skin* GetSkinByINI(const UString& ini_searching);

	Skin* GetSkin(HWND hwnd);
	std::multimap<int, Skin*> GetSkinsByLoadOrder(UStringView group = {});
	std::map<UString, Skin*>& GetAllSkins() { return m_Skins; }
	SkinRegistry& GetSkinRegistry() { return m_SkinRegistry; }

	const std::vector<UString>& GetAllLayouts() { return m_Layouts; }

	void RemoveSkin(Skin* skin);
	void AddUnmanagedSkin(Skin* skin);
	void RemoveUnmanagedSkin(Skin* skin);

	bool ActivateSkin(const UString& folderPath);
	bool ActivateSkin(const UString& folderPath, const UString& file);
	void ActivateSkin(int folderIndex, int fileIndex);
	void DeactivateSkin(Skin* skin, int folderIndex, bool save = true);
	void ToggleSkin(int folderIndex, int fileIndex);
	void ToggleSkinWithID(UINT id);

	const UString& GetPath() { return m_Path; }
	const UString& GetIniFile() { return m_IniFile; }
	const UString& GetDataFile() { return m_DataFile; }
	const UString& GetSettingsPath() { return m_SettingsPath; }
	const UString& GetSkinPath() { return m_SkinPath; }
	void SetSkinPath(const UString& skinPath);
	UString GetLayoutPath() { return m_SettingsPath + USTR("Layouts\\"); }
	UString GetPluginPath() { return m_Path + USTR("Plugins\\"); }
	UString GetUserPluginPath() { return m_SettingsPath + USTR("Plugins\\"); }
	UString GetAddonPath() { return m_SettingsPath + USTR("Addons\\"); }

	bool HasUserPluginPath() { return (_wcsicmp(m_Path.c_str(), m_SettingsPath.c_str()) != 0); }

	UString GetDefaultSkinPath() { return m_Path + USTR("Defaults\\Skins\\"); }
	UString GetDefaultLayoutPath() { return m_Path + USTR("Defaults\\Layouts\\"); }
	UString GetDefaultPluginPath() { return m_Path + USTR("Defaults\\Plugins\\"); }
	UString GetDefaultAddonPath() { return m_Path + USTR("Defaults\\Addons\\"); }

	const UString& GetDrive() { return m_Drive; }

	const UString& GetSkinEditor() { return m_SkinEditor; }
	void SetSkinEditor(const UString& path);
	const UString& GetStatsDate() { return m_StatsDate; }

	bool IsHardwareAccelerated() { return m_HardwareAccelerated; }
	void SetHardwareAccelerated(bool hardwareAccelerated);

	HWND GetWindow() { return m_Window; }

	HINSTANCE GetModuleInstance() { return m_Instance; }

	bool GetDebug() { return m_Debug; }

	GlobalOptions& GetGlobalOptions() { return m_GlobalOptions; }

	void ReloadSettings();
	void EditSettings();
	void EditSkinFile(const UString& name, const UString& iniFile);
	void OpenSkinFolder(const UString& name = UString());

	void InitializeStats();
	void WriteStats(bool bForce);
	void ResetStats();
	bool ReadDialogWindowPlacement(LPCWSTR key, WINDOWPLACEMENT& placement);
	void SaveDialogWindowPlacement(LPCWSTR key, const WINDOWPLACEMENT& placement);

	bool GetNewVersion() { return m_NewVersion; }
	void SetNewVersion() { m_NewVersion = true; }
	bool GetDisableAutoUpdate() { return m_DisableAutoUpdate; }
	void SetDisableAutoUpdate(bool check);
	bool GetDownloadedNewVersion() { return m_DownloadedNewVersion; }
	void SetDownloadedNewVersion() { m_DownloadedNewVersion = true; }
	bool GetLanguageStatus() { return m_LanguageObsolete; }
	void SetLanguageStatus(bool status) { m_LanguageObsolete = status; DialogManage::UpdateLanguageStatus(); }

	void ShowLogFile();

	bool GetDisableRDP() { return m_DisableRDP; }
	bool IsRedrawable() { return (!GetDisableRDP() || !GetSystemMetrics(SM_REMOTESESSION)); }

	bool GetDisableDragging() { return m_DisableDragging; }
	void SetDisableDragging(bool dragging);

	void SetUITheme(WindowsTheme::Mode mode);

	float GetDefaultZoom() { return m_DefaultZoom; }
	void SetDefaultZoom(int zoom);
	bool GetForceDefaultZoom() { return m_ForceDefaultZoom; }
	void SetForceDefaultZoom(bool force);
	bool HasExeDpiOverride() { return m_HasExeDpiOverride; }

	bool IsNormalStayDesktop() { return m_NormalStayDesktop; }

	void SetDebug(bool debug);

	int ShowMessage(HWND parent, const WCHAR* text, UINT type);

	bool IsMenuActive() { return m_ContextMenu.IsMenuActive(); }
	void ShowContextMenu(POINT pos, Skin* skin, HWND parentWindow = nullptr) { return m_ContextMenu.ShowMenu(pos, skin, parentWindow); }
	void ShowSkinCustomContextMenu(POINT pos, Skin* skin) { return m_ContextMenu.ShowSkinCustomMenu(pos, skin); }
	void ShowSkinSelectionContextMenu(POINT pos, Skin* skin, HWND parentWindow) { return m_ContextMenu.ShowSkinSelectionMenu(pos, skin, parentWindow); }

	const UString& GetTrayExecuteR() { return m_TrayExecuteR; }
	const UString& GetTrayExecuteM() { return m_TrayExecuteM; }
	const UString& GetTrayExecuteDR() { return m_TrayExecuteDR; }
	const UString& GetTrayExecuteDM() { return m_TrayExecuteDM; }

	void ExecuteBang(UStringView bang, std::vector<UString>& args, Skin* skin, BangTarget target = BangTarget::Default);
	void ExecuteCommand(const WCHAR* command, Skin* skin, bool multi = true);
	void DelayedExecuteCommand(const WCHAR* command, Skin* skin = nullptr);
	void ExecuteActionCommand(const WCHAR* command, Section* section);

	void RefreshAll();

	bool LoadLayout(const UString& name);
	void PreserveSetting(const UString& from, LPCTSTR key, bool replace = true);

	bool IsSkinAFavorite(const UString& folder, const UString& filename);
	void UpdateFavorites(const UString& folder, const UString& file, bool favorite);

	Gfx::Color& GetDefaultSelectionColor() { return m_DefaultSelectedColor; }

	const UString& GetBuildDate() { return m_BuildDate; }
	const UString& GetBuildHash() { return m_BuildHash; }

	static const std::vector<UStringView>& GetOldDefaultPlugins();

	friend class CommandHandler;
	friend class ContextMenu;
	friend class DialogManage;
	friend class DialogNewSkin;
	friend class GameMode;

private:
	Rainmeter();
	~Rainmeter();

	Rainmeter(const Rainmeter& other) = delete;
	Rainmeter& operator=(Rainmeter other) = delete;

	static LRESULT CALLBACK MainWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

	void ScheduleReattachGfxDevice();
	void ReattachGfxDevice();

	void ActivateActiveSkins();
	void CreateSkin(const UString& folderPath, const UString& file, bool hasSettings);
	void DeleteAllSkins();
	void DeleteAllUnmanagedSkins();
	void WriteActive(const UString& folderPath, int fileIndex);
	void ScanForSkins();
	void RescanSkinsIfNeeded(const UString& folderPath = USTR(""));
	void ScanForLayouts();
	void ReadFavorites();
	void ReadGeneralSettings(const UString& iniFile);
	void SetLoadOrder(int folderIndex, int order);
	int GetLoadOrder(const UString& folderPath);
	void UpdateDesktopWorkArea(bool reset);

	void ScheduleUpdateCheck(UINT interval);

	void CreateOptionsFile();
	void CreateDataFile();
	void CreateComponentFolders(bool defaultIniLocation);
	void EnsureSkinInstallerAssociation();
	void TestSettingsFile(bool bDefaultIniLocation);
	void CheckSettingsFileEncoding(const UString& iniFile);

	void ShowTrayIconIfNecessary();

	TrayIcon* m_TrayIcon;

	std::multimap<int, int> m_SkinOrders;
	std::map<UString, Skin*> m_Skins;
	std::list<Skin*> m_UnmanagedSkins;
	std::vector<UString> m_Layouts;
	std::vector<UString> m_Favorites;

	UString m_Path;
	UString m_IniFile;
	UString m_DataFile;
	UString m_StatsFile;
	UString m_SettingsPath;
	UString m_SkinPath;

	UString m_Drive;

	UString m_StatsDate;

	UString m_TrayExecuteR;
	UString m_TrayExecuteM;
	UString m_TrayExecuteDR;
	UString m_TrayExecuteDM;

	bool m_StatsInitialized;
	bool m_Debug;

	bool m_NewVersion;
	bool m_DisableAutoUpdate;
	bool m_DownloadedNewVersion;
	bool m_LanguageObsolete;

	bool m_HardwareAccelerated;
	bool m_ReattachGfxDeviceScheduled;

	bool m_DesktopWorkAreaChanged;
	bool m_DesktopWorkAreaType;
	std::map<UINT, RECT> m_DesktopWorkAreas;
	std::vector<RECT> m_OldDesktopWorkAreas;

	bool m_NormalStayDesktop;

	bool m_DisableRDP;

	bool m_DisableDragging;

	float m_DefaultZoom;
	bool m_ForceDefaultZoom;
	bool m_HasExeDpiOverride;

	UString m_SkinEditor;

	Gfx::Color m_DefaultSelectedColor;

	CommandHandler m_CommandHandler;
	ContextMenu m_ContextMenu;
	SkinRegistry m_SkinRegistry;

	ConfigParser* m_CurrentParser;

	HWND m_Window;

	HANDLE m_Mutex;
	HINSTANCE m_Instance;

	GlobalOptions m_GlobalOptions;

	UString m_BuildDate;
	UString m_BuildHash;
};

// Convenience function.
inline Rainmeter& GetRainmeter() { return Rainmeter::GetInstance(); }

#ifdef LIBRARY_EXPORTS
#define EXPORT_PLUGIN EXTERN_C
#else
#define EXPORT_PLUGIN EXTERN_C __declspec(dllimport)
#endif

EXPORT_PLUGIN int RainmeterMain(LPWSTR cmdLine);
