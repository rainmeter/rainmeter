// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "../Common/FileUtil.h"
#include "../Common/IniFile.h"
#include "../Common/MathParser.h"
#include "../Common/StringParser.h"
#include "Rainmeter.h"
#include "Language.h"
#include "System.h"
#include "TrayIcon.h"
#include "UpdateCheck.h"
#include "Util.h"
#include "VersionInfo.h"

#include <SoftPub.h>
#include <bcrypt.h>

namespace {

// To test a local release.ini file, set to e.g. L"C:\\Rainmeter\\release.ini"
UString LOCAL_STATUS_FILE = USTR("");

HINTERNET GetInternetHandle()
{
	// This will be leaked on quit, but that's not a problem.
	static HINTERNET s_InternetHandle = InternetOpen(USTR("Rainmeter"), INTERNET_OPEN_TYPE_PRECONFIG, nullptr, nullptr, 0);
	return s_InternetHandle;
}

}  // namespace

LPCWSTR Updater::s_UpdateURL = USTR("https://version.rainmeter.net/rainmeter/v5.ini");
LPCWSTR Updater::s_DownloadServer1 = USTR("https://github.com/rainmeter/rainmeter/");
LPCWSTR Updater::s_DownloadServer2 = USTR("https://builds.rainmeter.net/");

Updater::Updater() :
	m_FetchStatusTask(nullptr),
	m_FetchInstallerTask(nullptr),
	m_DownloadInstaller(true)
{
	if (!LOCAL_STATUS_FILE.empty())
	{
		if (_wcsnicmp(LOCAL_STATUS_FILE.c_str(), USTR("file://"), 7) != 0)
		{
			LOCAL_STATUS_FILE.insert(0, USTR("file://"));
		}
		s_UpdateURL = LOCAL_STATUS_FILE.c_str();
	}
}

Updater::~Updater()
{
}

Updater& Updater::GetInstance()
{
	static Updater s_Updater;
	return s_Updater;
}

void Updater::CheckForUpdates(bool download)
{
	m_DownloadInstaller = download;

	if (!m_FetchStatusTask && !m_FetchInstallerTask)
	{
		m_FetchStatusTask = Net::FetchTask::Create((void*)this, s_UpdateURL, {}, GetInternetHandle(), INTERNET_FLAG_RESYNCHRONIZE, StatusFetchResultCallback);
	}
}

bool Updater::InstallUpdate()
{
	auto& rainmeter = GetRainmeter();
	const UString& dataFile = rainmeter.GetDataFile();
	const UString path = rainmeter.GetSettingsPath() + USTR("Updates\\");
	const auto fileName = IniFile::ReadKey(dataFile, USTR("Rainmeter"), USTR("InstallerName"), USTR(""));
	bool runInstaller = false;

	if (!fileName.empty())
	{
		const auto sha256 = IniFile::ReadKey(dataFile, USTR("Rainmeter"), USTR("InstallerSha256"), USTR(""));
		runInstaller = !sha256.empty() && VerifyInstaller(path, fileName, sha256, false);
	}

	if (runInstaller)
	{
		const UString fullPath = path + fileName;
		const UString& installPath = rainmeter.GetPath();
		const UString isPortable = _wcsicmp(installPath.c_str(), rainmeter.GetSettingsPath().c_str()) == 0 ? USTR("1") : USTR("0");
		const UString is64Bit = wcscmp(APPBITS, USTR("64-bit")) == 0 ? USTR("64") : USTR("32");
		const UString args = fmt::format(USTR("/S /RESTART=1 /PORTABLE={} /VERSION={} /D={}"), isPortable, is64Bit, installPath);

		SHELLEXECUTEINFO info = { sizeof(info) };
		info.fMask = SEE_MASK_DOENVSUBST | SEE_MASK_FLAG_NO_UI;
		info.lpVerb = USTR("open");
		info.lpFile = fullPath.c_str();
		info.lpParameters = args.c_str();
		info.lpDirectory = path.c_str();
		info.nShow = SW_SHOWNORMAL;
		if (ShellExecuteEx(&info))
		{
			IniFile::Writer ini(dataFile);
			ini.DeleteKey(USTR("Rainmeter"), USTR("InstallerName"));
			ini.DeleteKey(USTR("Rainmeter"), USTR("InstallerSha256"));
			ini.DeleteKey(USTR("Rainmeter"), USTR("DeleteInstaller"));
			ini.Save();
			return true;
		}

		LogErrorF(USTR("Installer launch failed (ErrorCode=0x%08X): %s"), GetLastError(), fullPath.c_str());
	}
	else if (PathFileExists(path.c_str()))
	{
		System::RemoveFolder(path);
	}

	return false;
}

void Updater::CheckLanguageObsoleteStatus()
{
	if (m_ObsoleteLanguages.empty()) return;

	bool obsolete = false;
	const auto lcid = (unsigned)GetLanguage().GetLCID();
	MathParser mathParser;

	StringParser::ForEachToken(m_ObsoleteLanguages, USTR(','), [&](UStringView idString)
	{
		if (obsolete) return;

		StringParser id(idString);
		if (id.ConsumeRestUIntOrFormula(mathParser) == lcid)
		{
			obsolete = true;
		}
	});

	if (GetRainmeter().GetDebug())
	{
		WCHAR language[LOCALE_NAME_MAX_LENGTH] = { 0 };
		GetLocaleInfo(GetLanguage().GetLCID(), LOCALE_SENGLISHLANGUAGENAME, language, _countof(language));
		LogDebugF(USTR("Language status: %s (%s)"), obsolete ? USTR("Obsolete") : USTR("Current"), language);
	}

	GetRainmeter().SetLanguageStatus(obsolete);
}

void Updater::StatusFetchResultCallback(const Net::FetchTask* fetchTask, void* requestor, BYTE* data, DWORD dataSize, DWORD errorCode)
{
	auto updater = (Updater*)requestor;
	if (updater->m_FetchStatusTask != fetchTask) return;
	updater->m_FetchStatusTask = nullptr;

	std::optional<UString> version, downloadUrl, downloadHash, obsoleteLanguages;
	bool inRelease = false;
	IniFile::DecodedText::FromMemory(data, dataSize).Parse(
		[&](UStringView name)
		{
			inRelease = name == USTR("Release");
		},
		[&](UStringView key, UStringView value)
		{
			if (!inRelease) return;

			// First match wins for a duplicate key, as it does everywhere else.
			auto set = [&](std::optional<UString>& target) { if (!target) target = value; };

			if (key == USTR("Version")) set(version);
			else if (key == USTR("URL")) set(downloadUrl);
			else if (key == USTR("Hash")) set(downloadHash);
			else if (key == USTR("ObsoleteLanguages")) set(obsoleteLanguages);
		});

	if (!version || !downloadUrl || !downloadHash || !obsoleteLanguages)
	{
		LogErrorF(USTR("Invalid update .ini"));
		return;
	}

	updater->m_ObsoleteLanguages = std::move(*obsoleteLanguages);

	const UString& url = *downloadUrl;
	if (wcsncmp(url.c_str(), s_DownloadServer1, wcslen(s_DownloadServer1)) != 0 &&
			wcsncmp(url.c_str(), s_DownloadServer2, wcslen(s_DownloadServer2)) != 0)
	{
		LogErrorF(USTR("Invalid update .ini"));
		return;
	}

	updater->m_AvailableVersion.Set(*version);
	if (!updater->m_AvailableVersion.IsValid())
	{
		LogErrorF(USTR("Invalid update .ini"));
		return;
	}

	VersionHelper::Version rainmeterVersion(fmt::format(USTR("{}.{}"), VersionInfo::GetAppVersion(), VersionInfo::GetRevision()));
	if (!rainmeterVersion.IsValid() || updater->m_AvailableVersion <= rainmeterVersion)
	{
		return;
	}

	const bool isDevBuild = !LOCAL_STATUS_FILE.empty() || VersionInfo::GetRainmeterVersion() == 0;
	if (isDevBuild) return;

	LogNoticeF(USTR("New Rainmeter version %s available"), updater->m_AvailableVersion.Get().c_str());
	GetRainmeter().SetNewVersion();

	const UString& dataFile = GetRainmeter().GetDataFile();
	const auto lastCheck = IniFile::ReadKey(dataFile, USTR("Rainmeter"), USTR("LastCheck"), USTR("0"));
	VersionHelper::Version lastVersion(lastCheck.c_str());
	if (lastVersion.IsValid() && updater->m_AvailableVersion <= lastVersion &&
		IniFile::ReadKey(dataFile, USTR("Rainmeter"), USTR("InstallerName"), USTR("")).empty())
	{
		// Do not offer the same version again after the user dismisses its installer.
		return;
	}

	UString::size_type pos = url.rfind(USTR('/'));
	if (pos == UString::npos) return;

	UString fileName = USTR("Update-") + url.substr(pos + 1);

	const UString path = GetRainmeter().GetSettingsPath() + USTR("Updates\\");
	const UString fullPath = path + fileName;

	const UString& fileHash = *downloadHash;

	if (PathFileExists(fullPath.c_str()))
	{
		if (VerifyInstaller(path, fileName, fileHash, true))
		{
			GetRainmeter().SetDownloadedNewVersion();
			return;
		}
		DeleteFile(fullPath.c_str());
	}

	if (updater->m_DownloadInstaller)
	{
		updater->m_FetchInstallerTask = Net::FetchTask::Create((void*)updater, url, {}, GetInternetHandle(), INTERNET_FLAG_RESYNCHRONIZE, InstallerFetchResultCallback);
		if (updater->m_FetchInstallerTask)
		{
			updater->m_InstallerPath = path;
			updater->m_InstallerFile = fileName;
			updater->m_InstallerHash = fileHash;
		}
	}
}

void Updater::InstallerFetchResultCallback(const Net::FetchTask* fetchTask, void* requestor, BYTE* data, DWORD dataSize, DWORD errorCode)
{
	auto updater = (Updater*)requestor;
	if (updater->m_FetchInstallerTask != fetchTask) return;
	updater->m_FetchInstallerTask = nullptr;

	const UString path(std::move(updater->m_InstallerPath));
	const UString fileName(std::move(updater->m_InstallerFile));
	const UString fileHash(std::move(updater->m_InstallerHash));
	const UString fullPath = path + fileName;

	auto cleanup = [&]()
	{
		GetRainmeter().GetTrayIcon()->ShowUpdateNotification(updater->m_AvailableVersion.Get().c_str());

		DeleteFile(fullPath.c_str());
		System::RemoveFolder(path);
	};

	if (errorCode != ERROR_SUCCESS || !data)
	{
		LogErrorF(USTR("Installer download failed (ErrorCode=0x%08X): %s"), errorCode, fullPath.c_str());
		cleanup();
		return;
	}

	if (!VerifyInstallerHash(data, dataSize, fileHash))
	{
		cleanup();
		return;
	}

	CreateDirectory(path.c_str(), nullptr);

	HANDLE file = CreateFile(fullPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
	{
		LogErrorF(USTR("Installer file creation failed: %s"), fullPath.c_str());
		cleanup();
		return;
	}

	DWORD bytesWritten = 0;
	const BOOL writeSucceeded = WriteFile(file, data, dataSize, &bytesWritten, nullptr);
	CloseHandle(file);

	if (!writeSucceeded || bytesWritten != dataSize)
	{
		LogErrorF(USTR("Installer file write failed: %s"), fullPath.c_str());
		cleanup();
		return;
	}

	if (!VerifySignedInstaller(fullPath))
	{
		cleanup();
		return;
	}

	LPCWSTR dataFile = GetRainmeter().GetDataFile().c_str();
	IniFile::Writer ini(dataFile);
	ini.WriteKey(USTR("Rainmeter"), USTR("InstallerName"), fileName);
	ini.WriteKey(USTR("Rainmeter"), USTR("InstallerSha256"), fileHash);
	ini.Save();

	// Show tray notification only once per new version
	const UString lastCheck = IniFile::ReadKey(dataFile, USTR("Rainmeter"), USTR("LastCheck"), USTR("0"));
	VersionHelper::Version lastVersion(lastCheck.c_str());
	if (!lastVersion.IsValid()) lastVersion.Set(USTR("0"));

	if (updater->m_AvailableVersion > lastVersion)
	{
		const auto* availableVersionString = updater->m_AvailableVersion.Get().c_str();
		IniFile::WriteKey(dataFile, USTR("Rainmeter"), USTR("LastCheck"), availableVersionString);
		GetRainmeter().GetTrayIcon()->ShowInstallUpdateNotification(availableVersionString);
	}

	updater->CheckLanguageObsoleteStatus();
	GetRainmeter().SetDownloadedNewVersion();
}

bool Updater::VerifyInstallerHash(const BYTE* buffer, size_t size, const UString& sha256)
{
	NTSTATUS status = 0L;
	BCRYPT_ALG_HANDLE provider = nullptr;
	BCRYPT_HASH_HANDLE hashHandle = nullptr;
	PBYTE hash = nullptr;
	DWORD hashLength = 0;
	DWORD resultLength = 0;

	auto cleanup = [&](LPCWSTR func, bool ret) -> bool
	{
		if (!ret && func) LogErrorF(USTR("Verify installer error (%s): 0x%08x (%lu)"), func, status, status);
		if (hash) HeapFree(GetProcessHeap(), 0, hash);
		if (hashHandle) BCryptDestroyHash(hashHandle);
		if (provider) BCryptCloseAlgorithmProvider(provider, 0);
		return ret;
	};

	status = BCryptOpenAlgorithmProvider(&provider, BCRYPT_SHA256_ALGORITHM, nullptr, 0);
	if (status != 0) return cleanup(USTR("OpenProvider"), false);

	status = BCryptGetProperty(provider, BCRYPT_HASH_LENGTH, (PBYTE)&hashLength, sizeof(hashLength), &resultLength, 0);
	if (status != 0) return cleanup(USTR("GetProperty"), false);

	hash = (PBYTE)HeapAlloc(GetProcessHeap(), 0, hashLength);
	if (!hash)
	{
		status = STATUS_NO_MEMORY;
		return cleanup(USTR("No Memory"), false);
	}

	status = BCryptCreateHash(provider, &hashHandle, nullptr, 0, nullptr, 0, 0);
	if (status != 0) return cleanup(USTR("CreateHash"), false);

	status = BCryptHashData(hashHandle, (PUCHAR)buffer, (ULONG)size, 0);
	if (status != 0) return cleanup(USTR("HashData"), false);

	status = BCryptFinishHash(hashHandle, hash, hashLength, 0);
	if (status != 0) return cleanup(USTR("FinishHash"), false);

	UString hashStr;
	WCHAR hashChar[3] = { 0 };  // 2 chars + null terminator
	for (DWORD i = 0; i < hashLength; ++i)
	{
		_snwprintf_s(hashChar, _countof(hashChar), USTR("%02hhX"), hash[i]);
		hashStr += hashChar;
	}

	if (_wcsicmp(sha256.c_str(), hashStr.c_str()) != 0)
	{
		LogErrorF(USTR("Installer hash mismatch: %s != %s"), sha256.c_str(), hashStr.c_str());
		return cleanup(nullptr, false);
	}

	return cleanup(nullptr, true);
}

bool Updater::VerifyInstaller(const UString& path, const UString& fileName, const UString& sha256, bool writeToDataFile)
{
	const UString fullPath = path + fileName;
	size_t fileSize = 0;
	std::unique_ptr<BYTE[]> buffer = FileUtil::ReadFullFile(fullPath, &fileSize);
	if (!buffer) return false;

	if (!VerifyInstallerHash(buffer.get(), fileSize, sha256))
	{
		return false;
	}

	const bool isVerified = VerifySignedInstaller(fullPath);
	if (isVerified && writeToDataFile)
	{
		LPCWSTR dataFile = GetRainmeter().GetDataFile().c_str();
		IniFile::Writer ini(dataFile);
		ini.WriteKey(USTR("Rainmeter"), USTR("InstallerName"), fileName);
		ini.WriteKey(USTR("Rainmeter"), USTR("InstallerSha256"), sha256);
		ini.Save();
	}

	return isVerified;
}

bool Updater::VerifySignedInstaller(const UString& file)
{
	WINTRUST_FILE_INFO fileData = { 0 };
	fileData.cbStruct = sizeof(WINTRUST_FILE_INFO);
	fileData.pcwszFilePath = file.c_str();
	fileData.hFile = nullptr;
	fileData.pgKnownSubject = nullptr;

	GUID guid = WINTRUST_ACTION_GENERIC_VERIFY_V2;

	WINTRUST_DATA data = { 0 };
	data.cbStruct = sizeof(WINTRUST_DATA);
	data.pPolicyCallbackData = nullptr;
	data.pSIPClientData = nullptr;
	data.dwUIChoice = WTD_UI_NONE;
	data.fdwRevocationChecks = WTD_REVOKE_NONE;
	data.dwUnionChoice = WTD_CHOICE_FILE;
	data.pFile = &fileData;
	data.dwStateAction = WTD_STATEACTION_VERIFY;
	data.hWVTStateData = nullptr;
	data.dwProvFlags = WTD_SAFER_FLAG;  // See WinTrust.h WinVerifyTrust() notes
	data.pwszURLReference = nullptr;
	data.dwUIContext = WTD_UICONTEXT_EXECUTE;

	const LONG lStatus = WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &guid, &data);
	const bool isSuccessful = lStatus == ERROR_SUCCESS;
	if (!isSuccessful)
	{
		LogErrorF(USTR("Verifying installer failed with WinVerifyTrust error: %ld"), lStatus);
	}

	// Release state data
	data.dwStateAction = WTD_STATEACTION_CLOSE;
	WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &guid, &data);

	return isSuccessful;
}
