// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "Measure.h"
#include "../Common/String.h"

class PingTask;

class MeasurePing : public Measure
{
public:
	MeasurePing(Skin* skin, const WCHAR* name);
	virtual ~MeasurePing();

	MeasurePing(const MeasurePing& other) = delete;
	MeasurePing& operator=(MeasurePing other) = delete;

	UINT GetTypeID() override { return TypeID<MeasurePing>(); }

	void AdvanceUpdateCounter(UINT count) override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;

private:
	UString m_Destination;
	DWORD m_Timeout;
	double m_TimeoutValue;
	DWORD m_UpdateRate;
	DWORD m_UpdateRateCounter;
	UString m_FinishAction;
	double m_LastResult;
	PingTask* m_Task;
};
