// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include <vector>
#include "zip.h"
#include "../Common/Dialog.h"

class DialogPackage : public Dialog
{
public:
	static void Create(HINSTANCE hInstance, LPWSTR lpCmdLine);

	virtual INT_PTR HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) override;
	INT_PTR OnInitDialog(WPARAM wParam, LPARAM lParam);
	INT_PTR OnCommand(WPARAM wParam, LPARAM lParam);

	static DialogPackage* c_Dialog;

private:
	enum Id
	{
		Id_Tab = 1000,
		Id_NextButton,
		Id_BackButton,
		Id_CreatePackageButton,
		Id_CancelButton,
		Id_LoadPreviousButton
	};

	class TabInfo : public Tab
	{
	public:
		enum Id
		{
			Id_NameEdit = 1000,
			Id_AuthorEdit,
			Id_VersionEdit,
			Id_ComponentsList,
			Id_AddSkinButton,
			Id_AddLayoutButton,
			Id_AddPluginButton,
			Id_RemoveButton,
			Id_WhatIsLink,
			Id_DescriptionLabel = 1100,
			Id_InformationGroup,
			Id_NameLabel,
			Id_AuthorLabel,
			Id_VersionLabel,
			Id_ComponentsGroup
		};

		void Create(HWND owner) override;

		virtual void Initialize();

		virtual INT_PTR HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) override;
		INT_PTR OnCommand(WPARAM wParam, LPARAM lParam);
		INT_PTR OnNotify(WPARAM wParam, LPARAM lParam);

		void Update();
	};

	class TabOptions : public Tab
	{
	public:
		enum Id
		{
			Id_FileEdit = 1000,
			Id_FileBrowseButton,
			Id_DoNothingRadio,
			Id_LoadSkinRadio,
			Id_LoadSkinEdit,
			Id_LoadSkinBrowseButton,
			Id_LoadLayoutRadio,
			Id_LoadLayoutCombo,
			Id_RainmeterVersionEdit,
			Id_CreatingText,
			Id_CreatingBar,
			Id_SaveLabel = 1100,
			Id_AfterInstallGroup,
			Id_RequirementsGroup,
			Id_RainmeterVersionLabel
		};

		void Create(HWND owner) override;

		virtual void Initialize();

		virtual INT_PTR HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) override;
		INT_PTR OnCommand(WPARAM wParam, LPARAM lParam);

		void Update();
	};

	class TabAdvanced : public Tab
	{
	public:
		enum Id
		{
			Id_HeaderEdit = 1000,
			Id_HeaderBrowseButton,
			Id_VariableFilesEdit,
			Id_MergeSkinsCheck,
			Id_HelpLink,
			Id_HeaderLabel = 1100,
			Id_VariablesLabel
		};

		void Create(HWND owner) override;

		virtual void Initialize();

		virtual INT_PTR HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) override;
		INT_PTR OnCommand(WPARAM wParam, LPARAM lParam);
		INT_PTR OnNotify(WPARAM wParam, LPARAM lParam);

		void Update();
	};

	DialogPackage();
	virtual ~DialogPackage();

	struct Profile
	{
		UString name;
		UString skinFolder;
		UString timestamp;
	};

	void SetNextButtonState();
	void SetLoadPreviousButtonState();
	void UpdateTabs();

	static std::vector<Profile> GetProfiles();

	void ShowLoadPreviousMenu(HWND button);
	void SetSkinFolder(const UString& skinFolder);
	void LoadProfile(const UString& skinFolder);
	void SaveProfile();
	void DeleteProfile(const UString& section);

	bool CreatePackage();
	static unsigned __stdcall PackagerThreadProc(void* pParam);

	bool AddFileToPackage(const WCHAR* realPath, const WCHAR* zipPath);
	bool AddFolderToPackage(const UString& path, UString base, const WCHAR* zipPrefix);

	void ShowHelp();

	class SelectFolderDialog;
	class SelectPluginDialog;

	static UString SelectFolder(HWND parent, const UString& existingPath);

	static std::pair<UString, UString> SelectPlugin(HWND parent);

	TabInfo m_TabInfo;
	TabOptions m_TabOptions;
	TabAdvanced m_TabAdvanced;

	UString m_BackupTime;

	// Info tab
	UString m_Name;
	UString m_Author;
	UString m_Version;
	std::pair<UString, UString> m_SkinFolder;
	std::map<UString, UString> m_LayoutFolders;
	std::map<UString, std::pair<UString, UString>> m_PluginFolders;

	// Options tab
	UString m_TargetFile;
	UString m_OutputFolder;
	UString m_MinimumRainmeter;
	bool m_LoadLayout;
	UString m_Load;

	// Advanced tab
	UString m_HeaderFile;
	UString m_VariableFiles;
	bool m_MergeSkins;

	bool m_ProfileLoaded;
	bool m_OptionsCreated;
	DWORD m_TabItemSize;
	HANDLE m_PackagerThread;
	zipFile m_ZipFile;
	bool m_AllowNonAsciiFilenames;
};
