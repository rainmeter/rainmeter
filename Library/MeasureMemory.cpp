// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasureMemory.h"
#include "ConfigParser.h"
#include "../Common/HardwareUtil.h"

MeasureMemory::MeasureMemory(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_Total(false)
{
	const auto physical = HardwareUtil::GetPhysicalMemoryInfo();
	const auto swap = HardwareUtil::GetSwapMemoryInfo();
	if (physical && swap)
	{
		m_MaxValue = (double)(physical->total + swap->total);
	}
}

MeasureMemory::~MeasureMemory()
{
}

void MeasureMemory::UpdateValue()
{
	const auto physical = HardwareUtil::GetPhysicalMemoryInfo();
	const auto swap = HardwareUtil::GetSwapMemoryInfo();
	if (physical && swap)
	{
		m_MaxValue = (double)(physical->total + swap->total);
		m_Value = m_Total ? m_MaxValue : (double)(physical->used + swap->used);
	}
}

void MeasureMemory::ReadOptions(ConfigParser::OptionReader& reader)
{
	double oldMaxValue = m_MaxValue;
	Measure::ReadOptions(reader);
	m_MaxValue = oldMaxValue;

	m_Total = reader.ReadBool<"Total">(false);
}
