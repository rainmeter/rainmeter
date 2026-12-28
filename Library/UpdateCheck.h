// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Net.h"
#include "../Common/Version.h"

class Updater
{
public:
	static Updater& GetInstance();

	void CheckForUpdates(bool download);
	void CheckLanguageObsoleteStatus();
	bool InstallUpdate();

	static bool VerifyInstaller(const UString& path, const UString& fileName, const UString& sha256, bool writeToDataFile);

private:
	Updater();
	~Updater();

	Updater(const Updater& other) = delete;
	Updater& operator=(Updater other) = delete;

	static void StatusFetchResultCallback(const Net::FetchTask* fetchTask, void* requestor, BYTE* data, DWORD dataSize, DWORD errorCode);
	static void InstallerFetchResultCallback(const Net::FetchTask* fetchTask, void* requestor, BYTE* data, DWORD dataSize, DWORD errorCode);

	static bool VerifyInstallerHash(const BYTE* buffer, size_t size, const UString& sha256);
	static bool VerifySignedInstaller(const UString& file);

	Net::FetchTask* m_FetchStatusTask;
	Net::FetchTask* m_FetchInstallerTask;

	UString m_InstallerPath;
	UString m_InstallerFile;
	UString m_InstallerHash;
	UString m_ObsoleteLanguages;
	VersionHelper::Version m_AvailableVersion;

	bool m_DownloadInstaller;

	static LPCWSTR s_UpdateURL;
	static LPCWSTR s_DownloadServer1;
	static LPCWSTR s_DownloadServer2;
};

// Convenience function.
inline Updater& GetUpdater() { return Updater::GetInstance(); }
