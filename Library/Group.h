// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "../Common/Map.h"
#include "../Common/WinTypes.h"

bool ConsumeGroupSelector(UStringView& name);

class __declspec(novtable) Group
{
public:
	Group() {}
	virtual ~Group() {}

	Group(const Group& other) = delete;
	Group& operator=(Group other) = delete;

	void InitializeGroup(const UString& groups);

	const ankerl::unordered_dense::set<UString>& GetGroups() const { return m_Groups; }

	bool AddToGroup(const UString& group);
	bool BelongsToGroup(UStringView group) const;

private:
	UString& CreateGroup(UString& str) const;
	UString VerifyGroup(UStringView str) const;

	ankerl::unordered_dense::set<UString> m_Groups;
	UString m_OldGroups;
};
