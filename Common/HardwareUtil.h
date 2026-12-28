// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <cstdint>
#include <optional>

namespace HardwareUtil {

struct Times
{
	uint64_t idle;
	uint64_t total;
};

int GetProcessorCount();

// Processor 0 represents all logical processors. Individual processors start at 1.
std::optional<Times> GetProcessorTimes(int processor);

// Values are in bytes.
struct MemoryInfo
{
	uint64_t total;
	uint64_t used;
};

struct MemorySnapshot
{
	MemoryInfo physical;
	MemoryInfo swap;
};

std::optional<MemorySnapshot> GetMemorySnapshot();

// Battery flag values match the Power measure's Status2 values.
enum BatteryFlag : uint8_t
{
	BatteryHigh = 1,
	BatteryLow = 2,
	BatteryCritical = 4,
	BatteryCharging = 8,
	BatteryMissing = 128,
	BatteryUnknown = UINT8_MAX
};

struct PowerStatus
{
	bool onAC;
	uint8_t batteryFlags;
	uint8_t batteryPercent;
	uint32_t batteryLifetime;
	uint32_t batteryFullLifetime;
};

// Unknown percentages and lifetimes are UINT8_MAX and UINT32_MAX, respectively.
std::optional<PowerStatus> GetPowerStatus(uint32_t* error = nullptr);

// Processor frequency in Hz, when available.
std::optional<uint64_t> GetProcessorFrequency(uint32_t* error = nullptr);

}  // namespace HardwareUtil
