// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "ProcessUtil.h"
#include "ScopedFunction.h"
#include <TlHelp32.h>

namespace ProcessUtil {

void EnumerateProcesses(EnumerateProcessesCallback onProcess, void* context)
{
	HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snapshot == INVALID_HANDLE_VALUE) return;
	const auto closeSnapshot = Scoped([&] { CloseHandle(snapshot); });

	PROCESSENTRY32 entry = { sizeof(entry) };
	if (Process32First(snapshot, &entry))
	{
		do
		{
			onProcess(UString(entry.szExeFile), context);
		}
		while (Process32Next(snapshot, &entry));
	}
}

}  // namespace ProcessUtil
