// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"
#include "LuaScript.h"
#include "Skin.h"

class MeasureScript : public Measure
{
public:
	MeasureScript(Skin* skin, const WCHAR* name);
	virtual ~MeasureScript();

	MeasureScript(const MeasureScript& other) = delete;
	MeasureScript& operator=(MeasureScript other) = delete;

	virtual UINT GetTypeID() { return TypeID<MeasureScript>(); }

	virtual std::optional<UStringView> GetStringValue();
	virtual void Command(const UString& command);

	bool CommandWithReturn(UStringView command, UString& strValue, void* delayedLogEntry = nullptr);

	const UString& GetScriptFile() { return m_LuaScript.GetFile(); }

	void UninitializeLuaScript();

protected:
	virtual void Initialize();
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	virtual void UpdateValue();

private:
	LuaScript m_LuaScript;

	bool m_HasUpdateFunction;
	bool m_HasGetStringFunction;

	int m_ValueType;

	UString m_StringValue;
};
