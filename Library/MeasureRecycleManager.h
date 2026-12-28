// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"

class MeasureRecycleManager : public Measure
{
public:
	MeasureRecycleManager(Skin* skin, const WCHAR* name);
	virtual ~MeasureRecycleManager();

	MeasureRecycleManager(const MeasureRecycleManager& other) = delete;
	MeasureRecycleManager& operator=(MeasureRecycleManager other) = delete;

	UINT GetTypeID() override { return TypeID<MeasureRecycleManager>(); }

	void Command(const UString& command) override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;

private:
	void EmptyBin();
	void EmptyBinSilent();
	void EmptyBinWithFlags(DWORD flags);
	void OpenBin();

	enum class Type;
	Type m_Type;
};
