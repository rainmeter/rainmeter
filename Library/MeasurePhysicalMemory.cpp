// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasurePhysicalMemory.h"
#include "ConfigParser.h"
#include "../Common/HardwareUtil.h"

MeasurePhysicalMemory::MeasurePhysicalMemory(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_Total(false)
{
	if (const auto info = HardwareUtil::GetPhysicalMemoryInfo())
	{
		m_MaxValue = (double)info->total;
	}
}

MeasurePhysicalMemory::~MeasurePhysicalMemory()
{
}

void MeasurePhysicalMemory::UpdateValue()
{
	if (const auto info = HardwareUtil::GetPhysicalMemoryInfo())
	{
		m_MaxValue = (double)info->total;
		m_Value = m_Total ? m_MaxValue : (double)info->used;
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

