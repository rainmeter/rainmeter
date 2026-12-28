// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "StorageUtil.h"
#include "PathUtil.h"

namespace StorageUtil {

static UString ResolvePath(const UString& drive)
{
	UString path = drive;
	if (!path.empty()) PathUtil::AppendBackslashIfMissing(path);
	return path;
}

Volume::Volume(const UString& drive) : m_Path(ResolvePath(drive))
{
}

DriveType Volume::GetType() const
{
	if (m_Path.empty()) return DriveType::Removed;

	switch (GetDriveType(m_Path.c_str()))
	{
	case DRIVE_UNKNOWN: return DriveType::Unknown;
	case DRIVE_NO_ROOT_DIR: return DriveType::Removed;
	case DRIVE_REMOVABLE: return DriveType::Removable;
	case DRIVE_FIXED: return DriveType::Fixed;
	case DRIVE_REMOTE: return DriveType::Network;
	case DRIVE_CDROM: return DriveType::CDRom;
	case DRIVE_RAMDISK: return DriveType::Ram;
	default: return DriveType::Error;
	}
}

std::optional<uint64_t> Volume::GetTotalSpace() const
{
	if (m_Path.empty()) return std::nullopt;

	ULARGE_INTEGER total;
	if (!GetDiskFreeSpaceEx(m_Path.c_str(), nullptr, &total, nullptr)) return std::nullopt;

	return total.QuadPart;
}

std::optional<SpaceInfo> Volume::GetSpaceInfo(bool diskQuota) const
{
	if (m_Path.empty()) return std::nullopt;

	ULARGE_INTEGER total, free;
	if (!GetDiskFreeSpaceEx(m_Path.c_str(), diskQuota ? &free : nullptr, &total, diskQuota ? nullptr : &free))
	{
		return std::nullopt;
	}

	return SpaceInfo{ total.QuadPart, free.QuadPart };
}

UString Volume::GetLabel() const
{
	if (m_Path.empty()) return {};

	WCHAR name[MAX_PATH + 1];
	if (!GetVolumeInformation(m_Path.c_str(), name, MAX_PATH + 1, nullptr, nullptr, nullptr, nullptr, 0)) return {};
	return name;
}

}  // namespace StorageUtil
