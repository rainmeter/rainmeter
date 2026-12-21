// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "../Common/WinTypes.h"
#include "ConfigParser.h"
#include "Group.h"
#include "IniNameRegistry.h"

class Skin;

class __declspec(novtable) Section : public Group
{
public:
	virtual ~Section();

	Section(const Section& other) = delete;

	// Identifies the concrete type of the section (e.g. TypeID<MeterString>()).
	virtual UINT GetTypeID() = 0;

	// Identifies the base type of the section, i.e. either TypeID<Meter>() or TypeID<Measure>().
	virtual UINT GetBaseTypeID() = 0;

	const WCHAR* GetName() const { return m_Name.c_str(); }
	const UString& GetOriginalName() const { return m_Name; }
	IniSectionID GetSectionID() const { return m_ID; }

	bool HasDynamicVariables() const { return m_DynamicVariables; }
	void SetDynamicVariables(bool b) { m_DynamicVariables = b; }

	void ResetUpdateCounter() { m_UpdateCounter = m_UpdateDivider; }
	virtual void AdvanceUpdateCounter(UINT count);

	int GetUpdateCounter() const { return m_UpdateCounter; }
	int GetUpdateDivider() const { return m_UpdateDivider; }

	const UString& GetOnUpdateAction() { return m_OnUpdateAction; }
#ifdef _WIN32
	void DoUpdateAction();
#endif

	Skin* GetSkin() { return m_Skin; }
	void ReadOptions(ConfigParser& parser, bool allowMeterStyle);

protected:
	Section(Skin* skin, const WCHAR* name);

	virtual void ReadOptions(ConfigParser::OptionReader& reader);

	bool UpdateCounter();

	// Plugins may access this string through RmGetMeasureName(). This should never be modified to
	// ensure thread-safety.
	const UString m_Name;
	const IniSectionID m_ID;

	bool m_DynamicVariables;		// If true, the section contains dynamic variables
	int m_UpdateDivider;			// Divider for the update
	int m_UpdateCounter;			// Current update counter

	UString m_OnUpdateAction;

	Skin* m_Skin;
};
