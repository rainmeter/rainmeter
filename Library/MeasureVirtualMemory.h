// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Measure.h"

class MeasureVirtualMemory : public Measure
{
public:
	MeasureVirtualMemory(Skin* skin, const WCHAR* name);
	virtual ~MeasureVirtualMemory();

	MeasureVirtualMemory(const MeasureVirtualMemory& other) = delete;
	MeasureVirtualMemory& operator=(MeasureVirtualMemory other) = delete;

	UINT GetTypeID() override { return TypeID<MeasureVirtualMemory>(); }

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;

private:
	bool m_Total;
};
