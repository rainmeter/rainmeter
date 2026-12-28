// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "HardwareUtil.h"
#include <memory>
#include <vector>
#include <Powrprof.h>

namespace HardwareUtil {

struct ProcessorPerformanceInformation
{
	LARGE_INTEGER idleTime;
	LARGE_INTEGER kernelTime;
	LARGE_INTEGER userTime;
	LARGE_INTEGER reserved1[2];
	ULONG reserved2;
};

int GetProcessorCount()
{
	SYSTEM_INFO info;
	GetSystemInfo(&info);
	return (int)info.dwNumberOfProcessors;
}

static uint64_t FileTimeToTicks(const FILETIME& time)
{
	return ((uint64_t)time.dwHighDateTime << 32) | time.dwLowDateTime;
}

std::optional<Times> GetProcessorTimes(int processor)
{
	if (processor == 0)
	{
		FILETIME idle, kernel, user;
		if (!GetSystemTimes(&idle, &kernel, &user)) return std::nullopt;

		return Times{ FileTimeToTicks(idle), FileTimeToTicks(kernel) + FileTimeToTicks(user) };
	}

	if (processor < 0 || processor > GetProcessorCount()) return std::nullopt;

	using QuerySystemInformation = LONG (WINAPI *)(UINT, PVOID, ULONG, PULONG);
	static const auto query = (QuerySystemInformation)GetProcAddress(GetModuleHandle(L"ntdll"), "NtQuerySystemInformation");
	if (!query) return std::nullopt;

	constexpr UINT processorPerformanceInformation = 8;
	constexpr LONG lengthMismatch = (LONG)0xC0000004;
	ULONG size = sizeof(ProcessorPerformanceInformation) * GetProcessorCount();
	for (int attempt = 0; attempt < 5; ++attempt)
	{
		std::unique_ptr<BYTE[]> buffer(new BYTE[size]);
		ULONG returnedSize = 0;
		const LONG status = query(processorPerformanceInformation, buffer.get(), size, &returnedSize);
		if (status == 0)
		{
			if (returnedSize / sizeof(ProcessorPerformanceInformation) < (size_t)processor) return std::nullopt;

			const auto& cpu = ((const ProcessorPerformanceInformation*)buffer.get())[processor - 1];
			return Times{ (uint64_t)cpu.idleTime.QuadPart, (uint64_t)(cpu.kernelTime.QuadPart + cpu.userTime.QuadPart) };
		}

		if (status != lengthMismatch) return std::nullopt;

		// Some Windows versions do not report the required buffer size.
		size = returnedSize > size ? returnedSize : size + sizeof(ProcessorPerformanceInformation);
	}

	return std::nullopt;
}

std::optional<MemorySnapshot> GetMemorySnapshot()
{
	MEMORYSTATUSEX status{};
	status.dwLength = sizeof(status);
	if (!GlobalMemoryStatusEx(&status)) return std::nullopt;

	return MemorySnapshot{
		{ status.ullTotalPhys, status.ullTotalPhys - status.ullAvailPhys },
		{ status.ullTotalPageFile, status.ullTotalPageFile - status.ullAvailPageFile }
	};
}

std::optional<PowerStatus> GetPowerStatus(uint32_t* error)
{
	SYSTEM_POWER_STATUS status;
	if (!GetSystemPowerStatus(&status))
	{
		if (error) *error = GetLastError();
		return std::nullopt;
	}

	return PowerStatus{
		status.ACLineStatus == 1,
		status.BatteryFlag,
		status.BatteryLifePercent,
		status.BatteryLifeTime,
		status.BatteryFullLifeTime
	};
}

std::optional<uint64_t> GetProcessorFrequency(uint32_t* error)
{
	struct ProcessorPowerInformation
	{
		ULONG number;
		ULONG maxMhz;
		ULONG currentMhz;
		ULONG mhzLimit;
		ULONG maxIdleState;
		ULONG currentIdleState;
	};

	const int count = GetProcessorCount();
	if (count <= 0) return std::nullopt;

	std::vector<ProcessorPowerInformation> info(count);
	const LONG status = CallNtPowerInformation(ProcessorInformation, nullptr, 0,
		info.data(), (ULONG)(sizeof(ProcessorPowerInformation) * count));
	if (status != 0)
	{
		if (error) *error = (uint32_t)status;
		return std::nullopt;
	}

	return (uint64_t)info[0].currentMhz * 1000000;
}

}  // namespace HardwareUtil
