// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Measure.h"

#include "../Common/HardwareUtil.h"

class MeasureCPU : public Measure
{
public:
	MeasureCPU(Skin* skin, const WCHAR* name);
	virtual ~MeasureCPU();

	MeasureCPU(const MeasureCPU& other) = delete;
	MeasureCPU& operator=(MeasureCPU other) = delete;

	UINT GetTypeID() override { return TypeID<MeasureCPU>(); }

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;

private:
	int m_Processor;
	HardwareUtil::Times m_OldTimes;
};
