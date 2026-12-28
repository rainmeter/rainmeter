// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"
#include <cstdint>

class MeasurePower : public Measure
{
public:
	MeasurePower(Skin* skin, const WCHAR* name);
	virtual ~MeasurePower();

	MeasurePower(const MeasurePower& other) = delete;
	MeasurePower& operator=(MeasurePower other) = delete;

	UINT GetTypeID() override { return TypeID<MeasurePower>(); }

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;
	std::optional<UStringView> GetStringValue() override;

private:
	enum class PowerState
	{
		UNKNOWN,
		ACLINE,
		STATUS,
		STATUS2,
		LIFETIME,
		PERCENT,
		MHZ,
		HZ
	};

	void LogProcessorPowerError(uint32_t status);
	void LogPowerStatusError(uint32_t error);

	PowerState m_State;
	UString m_Format;
	bool m_SuppressError;
	bool m_HasBeenUpdated;
	uint32_t m_CachedBatteryLifeTime;
};
