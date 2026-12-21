// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Group.h"
#include "../Common/StringParser.h"
#include "../Common/StringUtil.h"
#include "../Common/WideString.h"

bool ConsumeGroupSelector(UStringView& name)
{
	return StringUtil::ConsumePrefixIgnoreCase(name, USTR("Group="));
}

void Group::InitializeGroup(const UString& groups)
{
	if (wcscmp(groups.c_str(), m_OldGroups.c_str()) != 0)
	{
		m_OldGroups = groups;
		m_Groups.clear();

		if (!groups.empty())
		{
			StringParser::ForEachToken(groups, USTR('|'), [&](UStringView token)
			{
				UString group(token);
				m_Groups.insert(CreateGroup(group));
			});
		}
	}
}

bool Group::AddToGroup(const UString& group)
{
	if (!group.empty() && m_Groups.find(VerifyGroup(group)) == m_Groups.end())
	{
		if (!m_OldGroups.empty())
		{
			m_OldGroups.append(1, USTR('|'));
		}

		m_OldGroups.append(group);

		StringParser::ForEachToken(group, USTR('|'), [&](UStringView token)
		{
			UString newGroup(token);
			m_Groups.insert(m_Groups.end(), CreateGroup(newGroup));
		});

		return true;
	}

	return false;
}

bool Group::BelongsToGroup(UStringView group) const
{
	enum class MatchMode
	{
		Single,
		Any,
		All
	};

	MatchMode mode = MatchMode::Single;
	StringParser parser(group);
	bool matches = false;
	bool first = true;
	while (true)
	{
		WCHAR delimiter;
		const auto token = parser.ConsumeUntilOrRest(USTR("&|"), StringParser::SkipWhitespace, &delimiter);
		if (delimiter)
		{
			const MatchMode nextMode = delimiter == USTR('&') ? MatchMode::All : MatchMode::Any;
			if (mode != MatchMode::Single && mode != nextMode) return false;

			mode = nextMode;
		}

		const auto name = VerifyGroup(token);
		const bool belongs = !name.empty() && m_Groups.find(name) != m_Groups.end();
		if (first)
		{
			matches = belongs;
		}
		else
		{
			matches = mode == MatchMode::All ? matches && belongs : matches || belongs;
		}

		if (!delimiter) return matches;

		first = false;
	}
}

UString& Group::CreateGroup(UString& str) const
{
	_wcsupr(str.data());
	return str;
}

UString Group::VerifyGroup(UStringView str) const
{
	UString strTmp;

	const auto pos = str.find_first_not_of(USTR(" \t\r\n"));
	if (pos != UStringView::npos)
	{
		// Trim white-space
		strTmp.assign(str, pos, str.find_last_not_of(USTR(" \t\r\n")) - pos + 1);

		CreateGroup(strTmp);
	}

	return strTmp;
}
