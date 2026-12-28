// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"

class MeasureRegistry : public Measure
{
public:
	MeasureRegistry(Skin* skin, const WCHAR* name);
	virtual ~MeasureRegistry();

	MeasureRegistry(const MeasureRegistry& other) = delete;
	MeasureRegistry& operator=(MeasureRegistry other) = delete;

	virtual UINT GetTypeID() { return TypeID<MeasureRegistry>(); }

	virtual std::optional<UStringView> GetStringValue();

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	virtual void UpdateValue();

private:
	enum class OutputType : BYTE
	{
		Value = 0,
		SubKeyList,
		ValueList
	};

	void Dispose();

	LocaleUtil::NumberFormat m_NumberFormat;
	OutputType m_OutputType;
	UString m_OutputDelimiter;
	UString m_RegKeyName;
	UString m_RegValueName;
	UString m_StringValue;
    HKEY m_RegKey;
    HKEY m_HKey;
};
