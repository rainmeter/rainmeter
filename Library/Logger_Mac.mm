// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#import <Foundation/Foundation.h>

#include "Logger.h"
#include "../Mac/NSStringUtil.h"

#include <unistd.h>

void Logger::StartLogFile()
{
	FILE* file = fopen(ToNSString(m_LogFilePath).fileSystemRepresentation, "a");
	SetLogToFile(file != nullptr);

	if (file)
	{
		fclose(file);
	}
	else
	{
		LogErrorF(USTR("Unable to open log file: %ls"), m_LogFilePath.c_str());
	}
}

void Logger::DeleteLogFile()
{
	StopLogFile();
	unlink(ToNSString(m_LogFilePath).fileSystemRepresentation);
}

void Logger::SetLogToFile(bool logToFile)
{
	m_LogToFile = logToFile;
}

void Logger::WriteToLogFile(const UString& message)
{
	NSString* text = ToNSString(message);
	NSLog(@"%@", text);

	if (!m_LogToFile) return;

	FILE* file = fopen(ToNSString(m_LogFilePath).fileSystemRepresentation, "a");
	if (!file)
	{
		StopLogFile();
		return;
	}

	if (text) fputs(text.UTF8String, file);
	fclose(file);
}

void Logger::LogVF(Level level, const WCHAR* source, const WCHAR* format, va_list args)
{
	// Foundation's %S takes a UTF-16 string. Convert the wide string specifiers
	// used by the shared logging code before passing its arguments through.
	NSMutableString* specifier = [ToNSString(format) mutableCopy];
	[specifier replaceOccurrencesOfString:@"%ls" withString:@"%S" options:0 range:NSMakeRange(0, specifier.length)];

	NSString* message = [[NSString alloc] initWithFormat:specifier arguments:args];
	const UString text = ToWideString(message);
	Log(level, source, text.c_str());
}
