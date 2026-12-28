// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasureDiskSpace.h"
#include "ConfigParser.h"
#include "Logger.h"
#include "../Common/StorageUtil.h"

MeasureDiskSpace::MeasureDiskSpace(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_Type(false),
	m_Total(false),
	m_Label(false),
	m_IgnoreRemovable(true),
	m_DiskQuota(true),
	m_OldTotalBytes()
{
}

MeasureDiskSpace::~MeasureDiskSpace()
{
}

void MeasureDiskSpace::UpdateValue()
{
	if (m_Drive.empty()) return;

	const StorageUtil::Volume volume(m_Drive);
	StorageUtil::DriveType type = volume.GetType();

	if (m_Type)
	{
		if (type == StorageUtil::DriveType::Unknown) type = StorageUtil::DriveType::Removed;
		m_Value = (double)type;

		switch (type)
		{
		case StorageUtil::DriveType::Removed: m_StringValue = USTR("Removed"); break;
		case StorageUtil::DriveType::Removable: m_StringValue = USTR("Removable"); break;
		case StorageUtil::DriveType::Fixed: m_StringValue = USTR("Fixed"); break;
		case StorageUtil::DriveType::Network: m_StringValue = USTR("Network"); break;
		case StorageUtil::DriveType::CDRom: m_StringValue = USTR("CDRom"); break;
		case StorageUtil::DriveType::Ram: m_StringValue = USTR("Ram"); break;
		default: m_StringValue = USTR("Error"); break;
		}
		return;
	}

	const bool available = type != StorageUtil::DriveType::Removed && (!m_IgnoreRemovable || type != StorageUtil::DriveType::Removable);
	std::optional<StorageUtil::SpaceInfo> space;
	if (available && type != StorageUtil::DriveType::CDRom)
	{
		space = volume.GetSpaceInfo(m_DiskQuota);
	}

	if (space)
	{
		m_Value = (double)(m_Total ? space->total : space->free);
		if (space->total != m_OldTotalBytes)
		{
			m_MaxValue = (double)space->total;
			m_OldTotalBytes = space->total;
		}
	}
	else
	{
		m_Value = 0.0;
		m_MaxValue = 0.0;
		m_OldTotalBytes = 0;
	}

	m_StringValue = m_Label && available ? volume.GetLabel() : UString();
}

std::optional<UStringView> MeasureDiskSpace::GetStringValue()
{
	if (m_Type || m_Label) return CheckSubstitute(m_StringValue);
	return std::nullopt;
}

void MeasureDiskSpace::ReadOptions(ConfigParser::OptionReader& reader)
{
	double oldMaxValue = m_MaxValue;
	Measure::ReadOptions(reader);
	m_MaxValue = oldMaxValue;

	reader.ReadString<"Drive">(m_Drive, USTR("C:\\"));
	m_Type = reader.ReadBool<"Type">(false);
	m_Total = reader.ReadBool<"Total">(false);
	m_Label = reader.ReadBool<"Label">(false);
	m_IgnoreRemovable = reader.ReadBool<"IgnoreRemovable">(true);
	m_DiskQuota = reader.ReadBool<"DiskQuota">(true);

	if (m_Drive.empty())
	{
		LogWarningF(this, USTR("FreeDiskSpace: Drive= empty"));
		m_Value = 0.0;
		m_MaxValue = 0.0;
		m_OldTotalBytes = 0;
		m_StringValue.clear();
	}
	else if (m_Type)
	{
		m_MaxValue = (double)StorageUtil::DriveType::Max;
		m_OldTotalBytes = 0;
	}
	else if (!m_Initialized)
	{
		const StorageUtil::Volume volume(m_Drive);
		const auto type = volume.GetType();
		m_OldTotalBytes = 0;
		if (type != StorageUtil::DriveType::Removed && type != StorageUtil::DriveType::CDRom &&
			(!m_IgnoreRemovable || type != StorageUtil::DriveType::Removable))
		{
			m_OldTotalBytes = volume.GetTotalSpace().value_or(0);
		}

		m_MaxValue = (double)m_OldTotalBytes;
	}
}
