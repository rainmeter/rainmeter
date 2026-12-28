// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "String.h"
#include <cstdint>
#include <optional>

namespace StorageUtil {

enum class DriveType
{
	Unknown   = -1,
	Error     = 0,
	Removed   = 1,
	Removable = 3,
	Fixed     = 4,
	Network   = 5,
	CDRom     = 6,
	Ram       = 7,

	Max       = Ram
};

struct SpaceInfo
{
	uint64_t total;
	uint64_t free;
};

class Volume
{
public:
	explicit Volume(const UString& drive);

	DriveType GetType() const;
	std::optional<uint64_t> GetTotalSpace() const;
	std::optional<SpaceInfo> GetSpaceInfo(bool diskQuota) const;
	UString GetLabel() const;

private:
	UString m_Path;
};

}  // namespace StorageUtil
