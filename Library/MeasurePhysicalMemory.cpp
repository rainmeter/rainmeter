// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasurePhysicalMemory.h"
#include "ConfigParser.h"
#include "../Common/HardwareUtil.h"

MeasurePhysicalMemory::MeasurePhysicalMemory(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_Total(false)
{
	if (const auto memory = HardwareUtil::GetMemorySnapshot())
	{
		m_MaxValue = (double)memory->physical.total;
	}
}

MeasurePhysicalMemory::~MeasurePhysicalMemory()
{
}

void MeasurePhysicalMemory::UpdateValue()
{
	if (const auto memory = HardwareUtil::GetMemorySnapshot())
	{
		m_MaxValue = (double)memory->physical.total;
		m_Value = m_Total ? m_MaxValue : (double)memory->physical.used;
	}
}

void MeasurePhysicalMemory::ReadOptions(ConfigParser::OptionReader& reader)
{
	double oldMaxValue = m_MaxValue;
	Measure::ReadOptions(reader);
	m_MaxValue = oldMaxValue;

	m_Total = reader.ReadBool<"Total">(false);
	if (m_Total)
	{
		m_Value = m_MaxValue;
	}
}

