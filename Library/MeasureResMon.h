// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"

class MeasureResMon : public Measure
{
public:
	MeasureResMon(Skin* skin, const WCHAR* name);
	virtual ~MeasureResMon();

	MeasureResMon(const MeasureResMon& other) = delete;
	MeasureResMon& operator=(MeasureResMon other) = delete;

	UINT GetTypeID() override { return TypeID<MeasureResMon>(); }

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;

private:
	enum class Type
	{
		GDI,
		USER,
		HANDLE,
		WINDOW
	};

	Type m_Type;
	UString m_ProcessName;
};
