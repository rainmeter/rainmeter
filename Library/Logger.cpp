// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "../Common/IniFile.h"
#include "Logger.h"
#include "DialogDebug.h"
#include "Util.h"
#include "Rainmeter.h"
#include "Section.h"
#include "Skin.h"
#include "System.h"
#include "resource.h"
#include "Measure.h"

namespace {

const size_t MAX_LOG_ENTIRES = 50;

}  // namespace

Logger::Logger() :
	m_LogToFile(false)
{
}

Logger::~Logger()
{
}

Logger& Logger::GetInstance()
{
	static Logger s_Logger;
	return s_Logger;
}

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

void Logger::StopLogFile()
{
	SetLogToFile(false);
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
	IniFile::WriteKey(GetRainmeter().GetIniFile(), USTR("Rainmeter"), USTR("Logging"), logToFile ? USTR("1") : USTR("0"));
}

void Logger::LogInternal(Level level, std::chrono::system_clock::time_point timestamp, const WCHAR* source, const WCHAR* msg)
{
	auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(timestamp.time_since_epoch());
	auto seconds = std::chrono::duration_cast<std::chrono::seconds>(milliseconds).count();
	auto time = localtime(&seconds);

	WCHAR timestampSz[128] = { 0 };
	size_t len = _snwprintf_s(
		timestampSz,
		_TRUNCATE,
		USTR("%02i:%02i:%02i.%03llu"),
		time->tm_hour,
		time->tm_min,
		time->tm_sec,
		milliseconds.count() % 1000);

	// Store up to MAX_LOG_ENTIRES entries.
	const auto& entry = m_Entries.emplace_back(level, UString(timestampSz, len), source, msg);
	if (m_Entries.size() > MAX_LOG_ENTIRES)
	{
		m_Entries.pop_front();
	}

	DialogDebug::AddLogItem(level, timestampSz, source, msg);
	WriteToLogFile(entry);
}

void Logger::WriteToLogFile(const Entry& entry)
{
#ifndef _DEBUG
	if (!m_LogToFile) return;
#endif

	const WCHAR* levelSz =
		(entry.level == Level::Error) ? USTR("ERRO") :
		(entry.level == Level::Warning) ? USTR("WARN") :
		(entry.level == Level::Notice) ? USTR("NOTE") :
		USTR("DBUG");

	UString message = levelSz;
	message += USTR(" (");
	message.append(entry.timestamp);
	message += USTR(") ");
	message += entry.source;
	message += USTR(": ");
	message += entry.message;
	message += USTR('\n');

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
		FILE* file = _wfopen(filePath, USTR("a+, ccs=UTF-8"));
		if (file)
		{
			fputws(message.c_str(), file);
			fclose(file);
		}
	}
}

void Logger::Log(Logger::Entry* entry)
{
	if (entry)
	{
		Log(entry->level, entry->source.c_str(), entry->message.c_str());
	}
}

void Logger::Log(Level level, const WCHAR* source, const WCHAR* msg)
{
	struct DelayedEntry
	{
		Level level;
		std::chrono::system_clock::time_point timestamp;
		UString source;
		UString message;
	};
	static std::list<DelayedEntry> s_DelayedEntries;

	std::chrono::system_clock::time_point timestamp = std::chrono::system_clock::now();

	std::unique_lock logLock(m_CsLog, std::try_to_lock);
	if (logLock)
	{
		// Log queued messages first.
		{
			std::lock_guard lock(m_CsLogDelay);

			while (!s_DelayedEntries.empty())
			{
				DelayedEntry& entry = s_DelayedEntries.front();
				LogInternal(entry.level, entry.timestamp, entry.source.c_str(), entry.message.c_str());

				s_DelayedEntries.erase(s_DelayedEntries.begin());
			}
		}

		// Log the actual message.
		LogInternal(level, timestamp, source, msg);
	}
	else
	{
		// Queue message.
		std::lock_guard lock(m_CsLogDelay);

		DelayedEntry entry = { level, timestamp, source, msg };
		s_DelayedEntries.push_back(entry);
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
		_snwprintf_s(buffer, bufSize, _TRUNCATE, USTR("Internal error: %s"), format);
	}

	_set_thread_local_invalid_parameter_handler(oldHandler);

	if (buffer)
	{
		Log(level, source, buffer);

		delete [] buffer;
		buffer = nullptr;
	}
}

UString GetSectionSourceString(Section* section)
{
	UString source;
	if (section)
	{
		Skin* skin = section->GetSkin();
		if (skin)
		{
			source = skin->GetSkinPath();
			source += USTR(" - ");
		}

		source += USTR('[');
		source += section->GetOriginalName();
		source += USTR(']');
	}
	return source;
}

void Logger::LogSection(Logger::Level level, Section* section, const WCHAR* message)
{
	const UString source = GetSectionSourceString(section);
	GetLogger().Log(level, source.c_str(), message);
}

void Logger::LogSectionVF(Logger::Level level, Section* section, const WCHAR* format, va_list args)
{
	const UString source = GetSectionSourceString(section);
	GetLogger().LogVF(level, source.c_str(), format, args);
}

void Logger::LogSkinVF(Logger::Level level, Skin* skin, const WCHAR* format, va_list args)
{
	UString source;
	if (skin)
	{
		source = skin->GetSkinPath();
	}
	GetLogger().LogVF(level, source.c_str(), format, args);
}

void Logger::LogSkinSVF(Logger::Level level, Skin* skin, const WCHAR* section, const WCHAR* format, va_list args)
{
	UString source;
	if (skin)
	{
		source = skin->GetSkinPath();
		if (section)
		{
			source += USTR(" - [");
			source += section;
			source += USTR(']');
		}
	}
	GetLogger().LogVF(level, source.c_str(), format, args);
}

void Logger::LogMeasureVF(Logger::Level level, Measure* measure, const WCHAR* format, va_list args)
{
	if (!measure || !measure->IsDisabled())
	{
		const UString source = GetSectionSourceString(measure);
		GetLogger().LogVF(level, source.c_str(), format, args);
	}
}
