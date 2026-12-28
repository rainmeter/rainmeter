// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"

struct FileViewParentData;

class MeasureFileView : public Measure
{
public:
	MeasureFileView(Skin* skin, const WCHAR* name);
	virtual ~MeasureFileView();

	MeasureFileView(const MeasureFileView& other) = delete;
	MeasureFileView& operator=(MeasureFileView other) = delete;

	UINT GetTypeID() override { return TypeID<MeasureFileView>(); }
	std::optional<UStringView> GetStringValue() override;
	void Command(const UString& command) override;

	class UpdateTask;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;

private:
	friend struct FileViewParentData;

	enum MeasureType : BYTE;
	enum DateType : BYTE;

	int GetTrueIndex(const FileViewParentData* parent) const;

	void SetParent(FileViewParentData* parent);

	MeasureType m_Type;
	DateType m_DateType;
	int m_IconSize;
	UString m_IconPath;
	int m_Index;
	bool m_IgnoreCount;

	UString m_StrValue;
	FileViewParentData* m_Parent;
};
