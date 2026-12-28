// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"

class MeasureString : public Measure
{
public:
	MeasureString(Skin* skin, const WCHAR* name);
	virtual ~MeasureString();

	MeasureString(const MeasureString& other) = delete;
	MeasureString& operator=(MeasureString other) = delete;

	virtual std::optional<UStringView> GetStringValue();

	virtual UINT GetTypeID() { return TypeID<MeasureString>(); }

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	virtual void UpdateValue();

private:
	LocaleUtil::NumberFormat m_NumberFormat;
	UString m_CurrentString;
	std::optional<UString> m_PendingString;
};
