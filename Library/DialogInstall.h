// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "unzip.h"
#include "../Common/Dialog.h"

class DialogInstall : public Dialog
{
public:
	static void Create(HINSTANCE hInstance, LPWSTR lpCmdLine);

	virtual INT_PTR HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) override;
	INT_PTR OnInitDialog(WPARAM wParam, LPARAM lParam);
	INT_PTR OnCommand(WPARAM wParam, LPARAM lParam);
	INT_PTR OnNotify(WPARAM wParam, LPARAM lParam);
	virtual void HandleDpiChange() override;

	static DialogInstall* c_Dialog;

private:
	friend class DialogPackage;

	enum Id
	{
		Id_Tab = 1000,
		Id_HeaderBitmap,
		Id_AdvancedButton,
		Id_InstallButton
	};

	class TabInstall : public Tab
	{
	public:
		enum Id
		{
			Id_NameText = 1000,
			Id_AuthorText,
			Id_VersionText,
			Id_ComponentsList,
			Id_ThemeCheckBox,
			Id_InProgressText,
			Id_Progress,
			Id_NameLabel = 1100,
			Id_AuthorLabel,
			Id_VersionLabel,
			Id_ComponentsLabel
		};

		void Create(HWND owner) override;

		virtual void Initialize();

		virtual INT_PTR HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) override;
		static INT_PTR OnNotify(WPARAM wParam, LPARAM lParam);
	};

	enum Timer
	{
		Thread = 1
	};

	enum PackageFormat
	{
		None,
		New,
		Old
	};

	enum PackageFlag
	{
		Backup    = 0x0001
	};

	struct PackageFooter
	{
		__int64 size;
		BYTE flags;
		char key[7];
	};

	DialogInstall(const WCHAR* file);
	virtual ~DialogInstall();

	bool ReadPackage();
	bool ReadOptions(const WCHAR* file);
	bool InstallPackage();
	void BeginInstall();
	static UINT __stdcall InstallThread(void* pParam);
	bool ExtractCurrentFile(const UString& fileName);
	int IsPluginNewer(const UString& item, const UString& itemPath);

	void LaunchRainmeter();
	void KeepVariables();
	void ArchivePlugin(const UString& folder, const UString& name);
	void UpdateHeaderBitmap();

	static void CleanLayoutFile(const WCHAR* file);

	static bool IsIgnoredSkin(const WCHAR* name);
	static bool IsIgnoredLayout(const WCHAR* name);
	static bool IsIgnoredAddon(const WCHAR* name);
	static bool IsIgnoredPlugin(const WCHAR* name);

	static int CompareVersions(const UString& strA, const UString& strB);
	static std::vector<UString> Tokenize(const UString& str, const UString& delimiters);
	static bool CreateDirectoryRecursive(const UString& path);
	static UString GetFileVersionString(const WCHAR* fileName);
	static UString GetWindowsVersionString();

	TabInstall m_TabInstall;

	HBITMAP m_HeaderBitmap;
	HBITMAP m_ScaledHeaderBitmap;

	HANDLE m_InstallThread;

	UString m_ErrorMessage;
	UString m_Name;
	UString m_Author;
	UString m_Version;

	unzFile m_PackageUnzFile;
	UString m_PackageFileName;
	UString m_PackageRoot;
	PackageFormat m_PackageFormat;
	std::set<UString> m_PackageSkins;
	std::set<UString> m_PackageLayouts;
	std::set<UString> m_PackageAddons;
	std::set<UString> m_PackageFonts;
	std::set<UString> m_PackagePlugins;

	bool m_BackupPackage;
	bool m_BackupSkins;
	bool m_MergeSkins;
	bool m_SystemFonts;
	bool m_ArchivePlugins;
	std::vector<UString> m_VariablesFiles;
	std::vector<UString> m_LoadSkins;
	UString m_LoadLayout;
};
