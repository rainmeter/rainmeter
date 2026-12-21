// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "../Common/IniFile.h"
#include "Logger.h"
#include "Util.h"
#include "Rainmeter.h"
#include "Section.h"
#include "Skin.h"
#include "System.h"
#include "resource.h"
#include "Measure.h"

void Logger::StartLogFile()
{
	const WCHAR* filePath = m_LogFilePath.c_str();
	if (_waccess_s(filePath, 0) != 0)
	{
		// Create empty log file.
		HANDLE file = CreateFile(filePath, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file != INVALID_HANDLE_VALUE)
		{
			CloseHandle(file);
		}
		else
		{
			const UString text = GetFormattedString(IDS_LogFileCreateFail, filePath);
			GetRainmeter().ShowMessage(nullptr, text.c_str(), MB_OK | MB_ICONERROR);
			SetLogToFile(false);
			return;
		}
	}

	SetLogToFile(true);
}

void Logger::DeleteLogFile()
{
	const WCHAR* filePath = m_LogFilePath.c_str();
	if (_waccess_s(filePath, 0) == 0)
	{
		const UString text = GetFormattedString(IDS_LogFileDelete, filePath);
		const int res = GetRainmeter().ShowMessage(nullptr, text.c_str(), MB_YESNO | MB_ICONQUESTION);
		if (res == IDYES)
		{
			SetLogToFile(false);
			System::RemoveFile(m_LogFilePath);
		}
	}
}

void Logger::SetLogToFile(bool logToFile)
{
	m_LogToFile = logToFile;
	IniFile::WriteKey(GetRainmeter().GetIniFile(), L"Rainmeter", L"Logging", logToFile ? L"1" : L"0");
}

void Logger::WriteToLogFile(const UString& message)
{
#ifdef _DEBUG
	_RPTW0(_CRT_WARN, message.c_str());
	if (!m_LogToFile) return;
#endif

	const WCHAR* filePath = m_LogFilePath.c_str();
	if (_waccess_s(filePath, 0) != 0)
	{
		// The file has been deleted manually.
		StopLogFile();
	}
	else
	{
		FILE* file = _wfopen(filePath, L"a+, ccs=UTF-8");
		if (file)
		{
			fputws(message.c_str(), file);
			fclose(file);
		}
	}
}

void Logger::LogVF(Level level, const WCHAR* source, const WCHAR* format, va_list args)
{
	auto getSize = [&]() -> size_t
	{
		errno = 0;
		size_t size = _vscwprintf(format, args);
		if (errno != 0 || size <= 0)
		{
			return 1024;
		}
		 return ++size;  // +1 for null termination
	};

	_invalid_parameter_handler oldHandler = _set_thread_local_invalid_parameter_handler(RmNullCRTInvalidParameterHandler);
	_CrtSetReportMode(_CRT_ASSERT, 0);

	const size_t bufSize = getSize();
	WCHAR* buffer = new WCHAR[bufSize];

	errno = 0;
	_vsnwprintf_s(buffer, bufSize, _TRUNCATE, format, args);
	if (errno != 0)
	{
		level = Level::Error;
		_snwprintf_s(buffer, bufSize, _TRUNCATE, L"Internal error: %s", format);
	}

	_set_thread_local_invalid_parameter_handler(oldHandler);

	if (buffer)
	{
		Log(level, source, buffer);

		delete [] buffer;
		buffer = nullptr;
	}
}
