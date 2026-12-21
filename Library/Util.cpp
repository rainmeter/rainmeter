// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Util.h"
#include "Language.h"
#include "Rainmeter.h"
#include "DialogDebug.h"
#include "System.h"

UINT GetUniqueID()
{
	static UINT id = 0;
	return id++;
}

const WCHAR* GetString(UINT id)
{
	switch (id)
	{
		case IDS_Ellipsis: return USTR("\u2026");
		case IDS_AddResources: return USTR("@Resources");
		case IDS_0Percent: return USTR("0%");
		case IDS_10Percent: return USTR("10%");
		case IDS_20Percent: return USTR("20%");
		case IDS_30Percent: return USTR("30%");
		case IDS_40Percent: return USTR("40%");
		case IDS_50Percent: return USTR("50%");
		case IDS_60Percent: return USTR("60%");
		case IDS_70Percent: return USTR("70%");
		case IDS_80Percent: return USTR("80%");
		case IDS_90Percent: return USTR("90%");
		case IDS_Approx100Percent: return USTR("~100%");
		case IDS_100Percent: return USTR("100%");
		case IDS_110Percent: return USTR("110%");
		case IDS_120Percent: return USTR("120%");
		case IDS_130Percent: return USTR("130%");
		case IDS_140Percent: return USTR("140%");
		case IDS_150Percent: return USTR("150%");
	}

	return GetLanguage().GetString(id);
}

UString GetFormattedString(UINT id, ...)
{
	LPWSTR pBuffer = nullptr;
	va_list args = nullptr;
	va_start(args, id);

	DWORD len = FormatMessage(FORMAT_MESSAGE_FROM_STRING | FORMAT_MESSAGE_ALLOCATE_BUFFER,
		GetString(id),
		0,
		0,
		(LPWSTR)&pBuffer,
		0,
		&args);

	va_end(args);

	UString tmpSz(len ? pBuffer : USTR(""), len);
	if (pBuffer) LocalFree(pBuffer);
	return tmpSz;
}

HICON GetIcon(UINT id, bool large)
{
	HINSTANCE hExe = GetModuleHandle(nullptr);
	HICON icon = nullptr;
	HRESULT hr = LoadIconMetric(hExe, MAKEINTRESOURCE(id), large ? LIM_LARGE : LIM_SMALL, &icon);
	if (SUCCEEDED(hr))
	{
		return icon;
	}

	return (HICON)LoadImage(
		hExe,
		MAKEINTRESOURCE(id),
		IMAGE_ICON,
		GetSystemMetrics(large ? SM_CXICON : SM_CXSMICON),
		GetSystemMetrics(large ? SM_CYICON : SM_CYSMICON),
		LR_SHARED);
}

HICON GetIconBySize(UINT id, int size)
{
	return (HICON)LoadImage(
		GetModuleHandle(nullptr),
		MAKEINTRESOURCE(id),
		IMAGE_ICON,
		size,
		size,
		LR_SHARED);
}

void RmNullCRTInvalidParameterHandler(const wchar_t* expression, const wchar_t* function, const wchar_t* file, unsigned int line, uintptr_t pReserved)
{

#ifdef _DEBUG
	if (function && file)
	{
		LogErrorF(USTR("Invalid parameter detected. Function: \"%s\" File: \"%s:%d\" Expression: \"%s\""), function, file, line, expression);
		return;
	}
#endif

	if (GetRainmeter().GetDebug())
	{
		LogError(USTR("Invalid parameter detected"));
	}
}
