// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasureQuote.h"
#include "ConfigParser.h"
#include "Skin.h"
#include <ctime>
#include <random>

template <typename T>
T GetRandomNumber(T size)
{
	static std::mt19937 s_Engine((unsigned)time(nullptr));
	std::uniform_int_distribution<T> distribution(0, size);
	return distribution(s_Engine);
}

MeasureQuote::MeasureQuote(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_PathName(),
	m_Separator(),
	m_Files(),
	m_FileText(),
	m_FileData(),
	m_StringValue()
{
}

MeasureQuote::~MeasureQuote()
{
}

void MeasureQuote::ReadOptions(ConfigParser::OptionReader& reader)
{
	Measure::ReadOptions(reader);

	const UString oldPathName = m_PathName;
	reader.ReadString<"PathName">(m_PathName, USTR(""));
	m_Skin->MakePathAbsolute(m_PathName);

	if (FileUtil::GetPathType(m_PathName) == FileUtil::PathType::Directory)
	{
		std::vector<UString> fileFilters;
		const UString& filter = reader.ReadString<"FileFilter">(USTR(""));
		if (!filter.empty())
		{
			size_t start = 0;
			size_t pos = filter.find(USTR(';'));
			while (pos != UString::npos)
			{
				fileFilters.push_back(filter.substr(start, pos - start));
				start = pos + 1;
				pos = filter.find(USTR(';'), pos + 1);
			}
			fileFilters.push_back(filter.substr(start));
		}

		const bool subfolders = reader.ReadInt<"Subfolders">(1) == 1;
		m_Files.clear();
		FileUtil::EnumerateFolder(m_PathName, fileFilters, subfolders, [](UString path, void* context)
		{
			((MeasureQuote*)context)->m_Files.push_back(std::move(path));
		}, this);
	}
	else
	{
		reader.ReadString<"Separator">(m_Separator, USTR("\n"));
		m_Files.clear();
	}

	if (m_PathName != oldPathName)
	{
		m_FileText.reset();
	}
}

void MeasureQuote::UpdateValue()
{
	m_Value = 0.0;

	if (m_Files.empty())
	{
		const auto fileData = FileUtil::GetFileInfo(m_PathName);
		if (!fileData)
		{
			m_FileText.reset();
			return;
		}

		const bool fileChanged = !m_FileText || *fileData != m_FileData;
		if (fileChanged)
		{
			UString text;
			if (!FileUtil::ReadTextFileWithAnsiFallback(m_PathName, text))
			{
				m_FileText.reset();
				return;
			}

			m_FileText = std::move(text);
			m_FileData = *fileData;
		}

		if (!m_FileText->empty())
		{
			const size_t position = GetRandomNumber(m_FileText->size() - 1);
			const size_t separator = m_FileText->find(m_Separator, position);
			const size_t start = separator == UString::npos ? 0 : separator + m_Separator.size();
			const size_t end = m_FileText->find(m_Separator, start);
			m_StringValue = m_FileText->substr(start, end - start);
		}
	}
	else
	{
		m_StringValue = m_Files[GetRandomNumber(m_Files.size() - 1)];
	}
}

std::optional<UStringView> MeasureQuote::GetStringValue()
{
	return CheckSubstitute(m_StringValue);
}
