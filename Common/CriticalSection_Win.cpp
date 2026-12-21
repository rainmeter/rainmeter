// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "CriticalSection.h"

CriticalSection::CriticalSection()
{
	// See http://stackoverflow.com/questions/804848/critical-sections-leaking-memory-on-vista-win2008/
	if (InitializeCriticalSectionEx(&m_CriticalSection, 0, CRITICAL_SECTION_NO_DEBUG_INFO) == FALSE)
	{
		InitializeCriticalSectionAndSpinCount(&m_CriticalSection, 0);
	}
}

CriticalSection::~CriticalSection()
{
	DeleteCriticalSection(&m_CriticalSection);
}

void CriticalSection::Enter()
{
	EnterCriticalSection(&m_CriticalSection);
}

void CriticalSection::Leave()
{
	LeaveCriticalSection(&m_CriticalSection);
}

bool CriticalSection::TryEnter()
{
	return TryEnterCriticalSection(&m_CriticalSection) != FALSE;
}
