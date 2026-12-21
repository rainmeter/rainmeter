// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasureCPU.h"
#include "Logger.h"
#include "../Common/HardwareUtil.h"
#include <algorithm>

MeasureCPU::MeasureCPU(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_Processor(),
	m_OldTimes{}
{
	m_MaxValue = 100.0;
}

MeasureCPU::~MeasureCPU()
{
}

void MeasureCPU::ReadOptions(ConfigParser::OptionReader& reader)
{
	Measure::ReadOptions(reader);

	int processor = reader.ReadInt<"Processor">(0);

	if (processor < 0 || processor > HardwareUtil::GetProcessorCount())
	{
		LogWarningF(this, USTR("CPU: Processor=%i is not valid"), processor);
		processor = 0;
	}

	if (processor != m_Processor)
	{
		m_Processor = processor;
		m_OldTimes = {};
	}
}

void MeasureCPU::UpdateValue()
{
	const auto times = HardwareUtil::GetProcessorTimes(m_Processor);
	if (!times) return;

	if (times->total > m_OldTimes.total && times->idle >= m_OldTimes.idle)
	{
		const double usage = 100.0 - (double)(times->idle - m_OldTimes.idle) /
			(times->total - m_OldTimes.total) * 100.0;
		m_Value = std::clamp(usage, 0.0, 100.0);
	}

	m_OldTimes = *times;
}
