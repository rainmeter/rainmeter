// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "HardwareUtil.h"
#include <mach/mach.h>
#include <sys/sysctl.h>
#include <algorithm>
#include <cstddef>

namespace HardwareUtil {

int GetProcessorCount()
{
	int count = 0;
	size_t size = sizeof(count);
	return sysctlbyname("hw.logicalcpu", &count, &size, nullptr, 0) == 0 ? count : 0;
}

std::optional<Times> GetProcessorTimes(int processor)
{
	if (processor < 0) return std::nullopt;

	natural_t count = 0;
	processor_info_array_t info = nullptr;
	mach_msg_type_number_t infoCount = 0;
	const mach_port_t host = mach_host_self();
	const kern_return_t status = host_processor_info(host, PROCESSOR_CPU_LOAD_INFO, &count, &info, &infoCount);
	mach_port_deallocate(mach_task_self(), host);
	if (status != KERN_SUCCESS) return std::nullopt;

	std::optional<Times> result;
	if (count > 0 && (natural_t)processor <= count && infoCount / CPU_STATE_MAX >= count)
	{
		Times times{};
		const natural_t first = processor == 0 ? 0 : processor - 1;
		const natural_t end = processor == 0 ? count : processor;
		for (natural_t i = first; i < end; ++i)
		{
			const integer_t* cpu = info + i * CPU_STATE_MAX;
			times.idle += (uint32_t)cpu[CPU_STATE_IDLE];
			times.total += (uint64_t)(uint32_t)cpu[CPU_STATE_IDLE] +
				(uint32_t)cpu[CPU_STATE_USER] + (uint32_t)cpu[CPU_STATE_SYSTEM] +
				(uint32_t)cpu[CPU_STATE_NICE];
		}
		result = times;
	}

	vm_deallocate(mach_task_self(), (vm_address_t)info, infoCount * sizeof(integer_t));
	return result;
}

std::optional<MemoryInfo> GetPhysicalMemoryInfo()
{
	uint64_t total = 0;
	size_t size = sizeof(total);
	if (sysctlbyname("hw.memsize", &total, &size, nullptr, 0) != 0) return std::nullopt;

	vm_statistics64_data_t stats{};
	mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
	vm_size_t pageSize = 0;
	const mach_port_t host = mach_host_self();
	const kern_return_t status = host_statistics64(host, HOST_VM_INFO64, (host_info64_t)&stats, &count);
	const kern_return_t pageSizeStatus = host_page_size(host, &pageSize);
	mach_port_deallocate(mach_task_self(), host);
	if (status != KERN_SUCCESS || pageSizeStatus != KERN_SUCCESS ||
		count < offsetof(vm_statistics64_data_t, total_uncompressed_pages_in_compressor) / sizeof(integer_t))
	{
		return std::nullopt;
	}

	// Exclude purgeable memory and file caches, which can be reclaimed.
	const uint64_t pages = (uint64_t)stats.internal_page_count + stats.wire_count + stats.compressor_page_count;
	const uint64_t used = (pages - std::min(pages, (uint64_t)stats.purgeable_count)) * pageSize;
	return MemoryInfo{ total, std::min(used, total) };
}

std::optional<MemoryInfo> GetSwapMemoryInfo()
{
	xsw_usage usage{};
	size_t size = sizeof(usage);
	if (sysctlbyname("vm.swapusage", &usage, &size, nullptr, 0) != 0) return std::nullopt;

	return MemoryInfo{ usage.xsu_total, usage.xsu_used };
}

}  // namespace HardwareUtil
