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

std::optional<MemoryInfo> GetPhysicalMemoryInfo();
std::optional<MemoryInfo> GetSwapMemoryInfo();

}  // namespace HardwareUtil
