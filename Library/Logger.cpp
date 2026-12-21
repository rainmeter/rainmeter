// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "../Common/WideString.h"
#include "Logger.h"
#include "Measure.h"
#include "Section.h"
#include "Skin.h"
#ifdef _WIN32
#include "DialogDebug.h"
#endif
#include "fmt/xchar.h"
#include <ctime>

namespace {

const size_t MAX_LOG_ENTRIES = 50;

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

void Logger::StopLogFile()
{
	SetLogToFile(false);
}

void Logger::LogInternal(Level level, std::chrono::system_clock::time_point timestamp, const WCHAR* source, const WCHAR* msg)
{
	const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(timestamp.time_since_epoch());
	const time_t seconds = std::chrono::duration_cast<std::chrono::seconds>(milliseconds).count();
	std::tm local = {};
#ifdef _WIN32
	localtime_s(&local, &seconds);
#else
	localtime_r(&seconds, &local);
#endif

	const UString timestampSz = fmt::format(USTR("{:02}:{:02}:{:02}.{:03}"),
		local.tm_hour, local.tm_min, local.tm_sec, milliseconds.count() % 1000);
	const auto& entry = m_Entries.emplace_back(level, timestampSz, source, msg);
	if (m_Entries.size() > MAX_LOG_ENTRIES)
	{
		m_Entries.pop_front();
	}

#ifdef _WIN32
	DialogDebug::AddLogItem(level, timestampSz.c_str(), source, msg);
#ifndef _DEBUG
	if (!m_LogToFile) return;
#endif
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

	WriteToLogFile(message);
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

	CriticalSectionTryLock lock(m_CsLog);
	if (lock)
	{
		// Log queued messages first.
		{
			CriticalSectionLock delayLock(m_CsLogDelay);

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
		CriticalSectionLock delayLock(m_CsLogDelay);

		DelayedEntry entry = { level, timestamp, source, msg };
		s_DelayedEntries.push_back(entry);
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
