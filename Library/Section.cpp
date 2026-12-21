// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Section.h"
#include "ConfigParser.h"
#include <algorithm>
#include "Skin.h"
#ifdef _WIN32
#include "Rainmeter.h"
#endif

Section::Section(Skin* skin, const WCHAR* name) :
	m_Name(name),
	m_ID(IniNameRegistry::InternSection(name)),
	m_DynamicVariables(false),
	m_UpdateDivider(1),
	m_UpdateCounter(1),
	m_Skin(skin)
{
}

Section::~Section()
{
}

void Section::ReadOptions(ConfigParser& parser, bool allowMeterStyle)
{
	auto optionReader = parser.GetInheritableOptionReader(this, allowMeterStyle);
	ReadOptions(optionReader);
}

// Read the common options specified in the ini file. The inherited classes must
// call this base implementation if they overwrite this method.
void Section::ReadOptions(ConfigParser::OptionReader& reader)
{
	const int defaultUpdateDivider =
		m_Skin ? m_Skin->GetDefaultUpdateDivider() : 1;
	int updateDivider = reader.ReadInt<"UpdateDivider">(defaultUpdateDivider);
	if (updateDivider != m_UpdateDivider)
	{
		m_UpdateCounter = m_UpdateDivider = updateDivider;
	}

	m_DynamicVariables = reader.ReadBool<"DynamicVariables">(false);

	reader.ReadActionString<"OnUpdateAction">(m_OnUpdateAction);

	const UString& group = reader.ReadString<"Group">(USTR(""));
	InitializeGroup(group);
}

void Section::AdvanceUpdateCounter(UINT count)
{
	if (m_UpdateDivider > 0) m_UpdateCounter = std::min(m_UpdateCounter + (int)count, m_UpdateDivider);
}

bool Section::UpdateCounter()
{
	++m_UpdateCounter;
	if (m_UpdateCounter < m_UpdateDivider) return false;
	m_UpdateCounter = 0;

	return true;
}

#ifdef _WIN32
void Section::DoUpdateAction()
{
	if (!m_OnUpdateAction.empty())
	{
		GetRainmeter().ExecuteActionCommand(m_OnUpdateAction.c_str(), this);
	}
}
#endif
