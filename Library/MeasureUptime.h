// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"

class MeasureUptime : public Measure
{
public:
	MeasureUptime(Skin* skin, const WCHAR* name);
	virtual ~MeasureUptime();

	MeasureUptime(const MeasureUptime& other) = delete;
	MeasureUptime& operator=(MeasureUptime other) = delete;

	virtual UINT GetTypeID() { return TypeID<MeasureUptime>(); }

	virtual std::optional<UStringView> GetStringValue();

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	virtual void UpdateValue();

private:
	bool m_AddDaysToHours;
	UString m_Format;
	double m_Seconds;
	bool m_SecondsDefined;
};
