// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasureVirtualMemory.h"
#include "ConfigParser.h"
#include "../Common/HardwareUtil.h"

MeasureVirtualMemory::MeasureVirtualMemory(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_Total(false)
{
	if (const auto memory = HardwareUtil::GetMemorySnapshot())
	{
		m_MaxValue = (double)memory->swap.total;
	}
}

MeasureVirtualMemory::~MeasureVirtualMemory()
{
}

void MeasureVirtualMemory::UpdateValue()
{
	if (const auto memory = HardwareUtil::GetMemorySnapshot())
	{
		m_MaxValue = (double)memory->swap.total;
		m_Value = m_Total ? m_MaxValue : (double)memory->swap.used;
	}
}

void MeasureVirtualMemory::ReadOptions(ConfigParser::OptionReader& reader)
{
	double oldMaxValue = m_MaxValue;
	Measure::ReadOptions(reader);
	m_MaxValue = oldMaxValue;

	m_Total = reader.ReadBool<"Total">(false);
}

