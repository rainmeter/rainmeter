// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "../Common/FileUtil.h"
#include "Measure.h"

class MeasureQuote : public Measure
{
public:
	MeasureQuote(Skin* skin, const WCHAR* name);
	virtual ~MeasureQuote();

	MeasureQuote(const MeasureQuote& other) = delete;
	MeasureQuote& operator=(MeasureQuote other) = delete;

	UINT GetTypeID() override { return TypeID<MeasureQuote>(); }

	std::optional<UStringView> GetStringValue() override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;

private:
	UString m_PathName;
	UString m_Separator;
	std::vector<UString> m_Files;
	std::optional<UString> m_FileText;
	FileUtil::FileInfo m_FileData;
	UString m_StringValue;
};
