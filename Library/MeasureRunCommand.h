// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Measure.h"
#include <memory>

enum OutputType
{
	OUTPUTTYPE_ANSI,
	OUTPUTTYPE_UTF8,
	OUTPUTTYPE_UTF16
};

class MeasureRunCommand : public Measure
{
public:
	MeasureRunCommand(Skin* skin, const WCHAR* name);
	virtual ~MeasureRunCommand();

	MeasureRunCommand(const MeasureRunCommand& other) = delete;
	MeasureRunCommand& operator=(MeasureRunCommand other) = delete;

	UINT GetTypeID() override { return TypeID<MeasureRunCommand>(); }

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void UpdateValue() override;
	std::optional<UStringView> GetStringValue() override;
	void Command(const UString& command) override;

private:
	void SetStatus(double status);
	void Run();
	void Close();
	void Kill();
	void Terminate(bool force);

	class RunCommandTask;
	struct SharedData;

	// Options
	UString m_Program;
	UString m_Parameter;
	UString m_FinishAction;
	UString m_OutputFile;
	UString m_Folder;
	WORD m_State;
	int m_Timeout;
	OutputType m_OutputType;

	// Internal values
	double m_Status;
	UString m_Result;
	std::shared_ptr<SharedData> m_Data;
	RunCommandTask* m_Task;
};
