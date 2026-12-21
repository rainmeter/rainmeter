// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#ifdef _WIN32
#include <Windows.h>
#else
#include <mutex>
#endif

class CriticalSection
{
public:
	CriticalSection();
	~CriticalSection();

	CriticalSection(const CriticalSection&) = delete;
	CriticalSection& operator=(const CriticalSection&) = delete;

	void Enter();
	void Leave();
	bool TryEnter();

private:
#ifdef _WIN32
	CRITICAL_SECTION m_CriticalSection;
#else
	std::recursive_mutex m_Mutex;
#endif
};

class CriticalSectionLock
{
public:
	CriticalSectionLock(CriticalSection& criticalSection) : m_CriticalSection(criticalSection)
	{
		m_CriticalSection.Enter();
	}

	~CriticalSectionLock()
	{
		m_CriticalSection.Leave();
	}

	CriticalSectionLock(const CriticalSectionLock&) = delete;
	CriticalSectionLock& operator=(const CriticalSectionLock&) = delete;

private:
	CriticalSection& m_CriticalSection;
};

// Like CriticalSectionLock, but gives up rather than waiting. Contextually false when the lock was
// already held elsewhere, which lets work that is not worth queueing up be skipped outright.
class CriticalSectionTryLock
{
public:
	CriticalSectionTryLock(CriticalSection& criticalSection) :
		m_CriticalSection(criticalSection),
		m_Entered(criticalSection.TryEnter())
	{
	}

	~CriticalSectionTryLock()
	{
		if (m_Entered) m_CriticalSection.Leave();
	}

	explicit operator bool() const { return m_Entered; }

	CriticalSectionTryLock(const CriticalSectionTryLock&) = delete;
	CriticalSectionTryLock& operator=(const CriticalSectionTryLock&) = delete;

private:
	CriticalSection& m_CriticalSection;
	bool m_Entered;
};
