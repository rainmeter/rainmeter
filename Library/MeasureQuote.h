// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"

class MeasureQuote : public Measure
{
public:
	MeasureQuote(Skin* skin, const WCHAR* name);
	virtual ~MeasureQuote();

	MeasureQuote(const MeasureQuote& other) = delete;
	MeasureQuote& operator=(MeasureQuote other) = delete;

	virtual UINT GetTypeID() { return TypeID<MeasureQuote>(); }

	virtual std::optional<UStringView> GetStringValue();

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	virtual void UpdateValue();

private:
	static void ScanFolder(std::vector<UString>& files, std::vector<UString>& filters, bool subfolders, const UString& path);

	UString m_PathName;
	UString m_Separator;
	std::vector<UString> m_Files;
	std::optional<UString> m_FileText;
	WIN32_FILE_ATTRIBUTE_DATA m_FileData;
	UString m_StringValue;
};
