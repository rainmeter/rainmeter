// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Measure.h"

class MeasureMemory : public Measure
{
public:
	MeasureMemory(Skin* skin, const WCHAR* name);
	virtual ~MeasureMemory();

	MeasureMemory(const MeasureMemory& other) = delete;
	MeasureMemory& operator=(MeasureMemory other) = delete;

	UINT GetTypeID() override { return TypeID<MeasureMemory>(); }

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;

private:
	bool m_Total;
};
