// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "CriticalSection.h"

CriticalSection::CriticalSection() = default;

CriticalSection::~CriticalSection() = default;

void CriticalSection::Enter()
{
	m_Mutex.lock();
}

void CriticalSection::Leave()
{
	m_Mutex.unlock();
}

bool CriticalSection::TryEnter()
{
	return m_Mutex.try_lock();
}
