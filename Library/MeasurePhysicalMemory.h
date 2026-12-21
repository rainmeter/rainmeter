// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Measure.h"

class MeasurePhysicalMemory : public Measure
{
public:
	MeasurePhysicalMemory(Skin* skin, const WCHAR* name);
	virtual ~MeasurePhysicalMemory();

	MeasurePhysicalMemory(const MeasurePhysicalMemory& other) = delete;
	MeasurePhysicalMemory& operator=(MeasurePhysicalMemory other) = delete;

	UINT GetTypeID() override { return TypeID<MeasurePhysicalMemory>(); }

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;

private:
	bool m_Total;
};
