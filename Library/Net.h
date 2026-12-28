// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <Windows.h>
#include "../Common/String.h"
#include "AsyncTask.h"

namespace Net {

// Async task to download an URL to a file.
class DownloadTask : public AsyncTask
{
public:
	typedef void (* ResultCallback)(const DownloadTask*, void*, const UString&, HRESULT result);

	static DownloadTask* Create(void* requestor, UString url, UString path, ResultCallback resultCallback);

private:
	DownloadTask(void* requestor, UString url, UString path, ResultCallback resultCallback);
	virtual ~DownloadTask() {}

	void StartWorkOnWorkerThread() override;
	void FinishWorkOnMainThread() override;

	// Request
	UString m_Url;
	UString m_Path;
	ResultCallback m_ResultCallback = nullptr;

	// Result
	HRESULT m_Result = E_FAIL;
};

// Async task to fetch an URL from the web.
class FetchTask : public AsyncTask
{
public:
	typedef void (* ResultCallback)(const FetchTask*, void*, BYTE*, DWORD, DWORD);

	static FetchTask* Create(void* requestor, UString url, UString headers, HINTERNET internetHandle, DWORD internetFlags, ResultCallback resultCallback);

private:
	FetchTask(void* requestor, UString url, UString headers, HINTERNET internetHandle, DWORD internetFlags, ResultCallback resultCallback);
	virtual ~FetchTask();

	void StartWorkOnWorkerThread() override;
	void FinishWorkOnMainThread() override;

	BYTE* FetchData();

	// Request
	UString m_Url;
	UString m_Headers;
	HINTERNET m_InternetHandle = nullptr;
	DWORD m_InternetFlags = 0;
	ResultCallback m_ResultCallback = nullptr;

	// Result
	BYTE* m_Data = nullptr;
	DWORD m_DataSize = 0;
	DWORD m_ErrorCode = 0;
};

}  // namespace Net
