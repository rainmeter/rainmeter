// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"

class MeasureAdvancedCPU : public Measure
{
public:
	MeasureAdvancedCPU(Skin* skin, const WCHAR* name);
	virtual ~MeasureAdvancedCPU();

	MeasureAdvancedCPU(const MeasureAdvancedCPU& other) = delete;
	MeasureAdvancedCPU& operator=(MeasureAdvancedCPU other) = delete;

	UINT GetTypeID() override { return TypeID<MeasureAdvancedCPU>(); }
	std::optional<UStringView> GetStringValue() override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;

private:
	void ReadProcessList(const UString& value, std::vector<UString>& processList);
	bool CheckProcess(const WCHAR* name);

	std::vector<UString> m_Includes;
	std::vector<UString> m_Excludes;
	UString m_IncludesCache;
	UString m_ExcludesCache;
	int m_TopProcess;
	UString m_TopProcessName;
};
