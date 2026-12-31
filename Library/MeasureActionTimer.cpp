// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasureActionTimer.h"
#include "AsyncTask.h"
#include "CommandHandler.h"
#include "ConfigParser.h"
#include "Logger.h"
#include "Rainmeter.h"
#include "../Common/StringParser.h"

class MeasureActionTimer::ActionTimerTask : public AsyncTask
{
public:
	static ActionTimerTask* Create(MeasureActionTimer* measure, size_t index)
	{
		auto* task = new ActionTimerTask(measure, index);
		if (!task->Start())
		{
			delete task;
			return nullptr;
		}

		return task;
	}

	void Cancel()
	{
		AbortWhenPossible();
		SetEvent(m_StopEvent);
	}

private:
	ActionTimerTask(MeasureActionTimer* measure, size_t index) :
		AsyncTask(measure),
		m_Data(measure->m_Data),
		m_ActionIndex(index)
	{
	}

	~ActionTimerTask() override
	{
		if (m_StopEvent) CloseHandle(m_StopEvent);
	}

	bool Start()
	{
		m_StopEvent = CreateEvent(nullptr, TRUE, FALSE, nullptr);
		return m_StopEvent && AsyncTask::Start();
	}

	void StartWorkOnWorkerThread() override;
	void FinishWorkOnMainThread() override;

	std::shared_ptr<MeasureActionTimer::SharedData> m_Data;
	size_t m_ActionIndex;
	HANDLE m_StopEvent = nullptr;
};

void MeasureActionTimer::ActionTimerTask::StartWorkOnWorkerThread()
{
	auto rainmeterWindow = GetRainmeter().GetWindow();

	size_t commandIndex = 0;
	while (!m_AbortRequested)
	{
		LONGLONG waitTime = 0;

		{
			CriticalSectionLock lock(*m_Data->criticalSection);
			if (m_AbortRequested) break;
			if (!m_Data->active) break;

			if (m_ActionIndex >= m_Data->actions.size()) break;

			const auto& action = m_Data->actions[m_ActionIndex];
			if (commandIndex >= action.commands.size()) break;

			const auto& command = action.commands[commandIndex].c_str();
			if (_wcsnicmp(command, L"WAIT ", 5) == 0)
			{
				waitTime = _wcstoi64(command + 5, nullptr, 10);
			}
			else
			{
				auto message = new ExecuteMessage{ m_Data, m_ActionIndex, commandIndex, action.generation };
				if (!PostMessage(rainmeterWindow, WM_RAINMETER_HANDLE_ACTION_TIMER_EXECUTE, (WPARAM)message, 0))
				{
					delete message;
				}
			}
		}

		if (waitTime > 0)
		{
			const DWORD timeout = (DWORD)std::min(waitTime, (LONGLONG)INFINITE - 1);
			if (WaitForSingleObject(m_StopEvent, timeout) != WAIT_TIMEOUT) return;
		}

		++commandIndex;
	}
}

void MeasureActionTimer::ActionTimerTask::FinishWorkOnMainThread()
{
	if (!m_AbortRequested)
	{
		CriticalSectionLock lock(*m_Data->criticalSection);
		if (m_Data->active && m_ActionIndex < m_Data->actions.size() && m_Data->actions[m_ActionIndex].task == this)
		{
			m_Data->actions[m_ActionIndex].task = nullptr;
		}
	}
}

MeasureActionTimer::MeasureActionTimer(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_Data(std::make_shared<SharedData>(skin)),
	m_IgnoreWarnings(false)
{
	static const bool s_BangsRegistered = []()
	{
		REGISTER_MEASURE_BANG(MeasureActionTimer, ExecuteBang, L"ActionTimer:Execute");
		REGISTER_MEASURE_BANG(MeasureActionTimer, StopBang, L"ActionTimer:Stop");
		return true;
	} ();
}

MeasureActionTimer::~MeasureActionTimer()
{
	CriticalSectionLock lock(*m_Data->criticalSection);

	// The worker may keep the shared data alive so we need another flag that code can check to see
	// whether the measure still exists.
	m_Data->active = false;

	for (auto& action : m_Data->actions)
	{
		if (action.task)
		{
			action.task->Cancel();
			action.task = nullptr;
		}
	}
}

void MeasureActionTimer::ReadOptions(ConfigParser::OptionReader& reader)
{
	auto& parser = m_Skin->GetParser();
	Measure::ReadOptions(reader);

	size_t index = 1;
	std::wstring action = reader.ReadString<"ActionList1">(L"", { .sectionVariables = false });
	while (!action.empty())
	{
		std::vector<std::wstring> tokens;
		StringParser::Split(action, L'|', tokens);

		for (size_t i = 0; i < tokens.size(); ++i)
		{
			StringParser token(tokens[i]);
			if (token.Consume(L"REPEAT "))
			{
				// "REPEAT ActionName, WaitTime, Count"
				std::wstring name(token.ConsumeUntil(L',', StringParser::SkipWhitespace));
				std::wstring waitTime(token.ConsumeUntil(L',', StringParser::SkipWhitespace));
				std::wstring count(token.ConsumeUntilOrRest(L',', StringParser::SkipWhitespace));
				if (!name.empty() && !waitTime.empty() && !count.empty() && token.IsConsumed())
				{
					tokens.erase(tokens.begin() + i);

					parser.ReplaceMeasures(waitTime);
					parser.ReplaceMeasures(count);

					const std::wstring repeatedAction = reader.ReadString(name.c_str(), L"[]", { .sectionVariables = false });
					const std::wstring wait = L"Wait " + waitTime;
					const int size = (_wtoi(count.c_str()) * 2) - 1;
					if (size <= 0)
					{
						continue;
					}

					size_t j = 0;
					for (; j < (size_t)size; ++j)
					{
						tokens.insert(tokens.begin() + (i + j), (j % 2 == 0) ? repeatedAction : wait);
					}

					i += j - 1;
				}
			}
			else if (token.Consume(L"WAIT "))
			{
				parser.ReplaceMeasures(tokens[i]);
			}
			else
			{
				tokens[i] = reader.ReadString(tokens[i].c_str(), L"[]", { .sectionVariables = false });
			}
		}

		{
			CriticalSectionLock lock(*m_Data->criticalSection);
			if (index <= m_Data->actions.size())
			{
				m_Data->actions[index - 1].commands = std::move(tokens);
			}
			else
			{
				m_Data->actions.emplace_back(Action{ std::move(tokens) });
			}
		}

		WCHAR buffer[64];
		_snwprintf_s(buffer, _TRUNCATE, L"ActionList%zu", ++index);
		reader.ReadString(action, buffer, L"", { .sectionVariables = false });
	}

	m_IgnoreWarnings = reader.ReadInt<"IgnoreWarnings">(0) != 0;
}

void MeasureActionTimer::Command(const std::wstring& command)
{
	const WCHAR* args = command.c_str();
	if (_wcsnicmp(args, L"EXECUTE", 7) == 0)
	{
		ExecuteBang(args + 7);
	}
	else if (_wcsnicmp(args, L"STOP", 4) == 0)
	{
		StopBang(args + 4);
	}
	else
	{
		LogErrorF(this, L"Unknown command: %s", args);
	}
}

void MeasureActionTimer::ExecuteBang(const WCHAR* index)
{
	const size_t number = (size_t)(_wtoi(index) - 1);

	CriticalSectionLock lock(*m_Data->criticalSection);
	if (number < m_Data->actions.size())
	{
		if (!m_Data->actions[number].task)
		{
			m_Data->actions[number].task = ActionTimerTask::Create(this, number);
		}
		else if (!m_IgnoreWarnings)
		{
			LogWarningF(this, L"'ActionList%i' is currently running", (int)number + 1);
		}
	}
	else if (!m_IgnoreWarnings)
	{
		LogWarningF(this, L"Invalid index '%i'", (int)number + 1);
	}
}

void MeasureActionTimer::StopBang(const WCHAR* index)
{
	const size_t number = (size_t)(_wtoi(index) - 1);

	CriticalSectionLock lock(*m_Data->criticalSection);
	if (number < m_Data->actions.size())
	{
		if (m_Data->actions[number].task)
		{
			m_Data->actions[number].task->Cancel();
			m_Data->actions[number].task = nullptr;
		}

		++m_Data->actions[number].generation;
	}
	else if (!m_IgnoreWarnings)
	{
		LogWarningF(this, L"Invalid index '%i'", (int)number + 1);
	}
}

void MeasureActionTimer::HandleExecuteMessage(WPARAM wParam, LPARAM lParam)
{
	auto message = (ExecuteMessage*)wParam;
	if (auto data = message->data.lock())
	{
		std::wstring command;
		Skin* skin = nullptr;

		{
			CriticalSectionLock lock(*data->criticalSection);
			if (data->active &&
				message->actionIndex < data->actions.size() &&
				message->commandIndex < data->actions[message->actionIndex].commands.size() &&
				message->generation == data->actions[message->actionIndex].generation)
			{
				command = data->actions[message->actionIndex].commands[message->commandIndex];
				skin = data->skin;
			}
		}

		if (skin && GetRainmeter().HasSkin(skin))
		{
			GetRainmeter().ExecuteCommand(command.c_str(), skin);
		}
	}

	delete message;
}
