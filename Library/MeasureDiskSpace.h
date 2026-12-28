// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"

class MeasureDiskSpace : public Measure
{
public:
	MeasureDiskSpace(Skin* skin, const WCHAR* name);
	virtual ~MeasureDiskSpace();

	MeasureDiskSpace(const MeasureDiskSpace& other) = delete;
	MeasureDiskSpace& operator=(MeasureDiskSpace other) = delete;

	UINT GetTypeID() override { return TypeID<MeasureDiskSpace>(); }

	std::optional<UStringView> GetStringValue() override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;

private:
	UString m_Drive;
	UString m_StringValue;
	bool m_Type;
	bool m_Total;
	bool m_Label;
	bool m_IgnoreRemovable;
	bool m_DiskQuota;

	ULONGLONG m_OldTotalBytes;
};
