// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"

class GameMode
{
public:
	static GameMode& GetInstance();

	void Initialize();

	void OnTimerEvent(WPARAM wParam);

	bool IsDisabled() { return m_State == State::Disabled; }
	bool IsEnabled() { return m_State == State::Enabled; }
	bool IsLayoutEnabled() { return m_State == State::LayoutEnabled; }
	bool IsForcedExit() { return m_State == State::ForcedExit; }

	UString& GetOnStartAction() { return m_OnStartAction; }
	void SetOnStartAction(const UString& action);
	void SetOnStartAction(UINT index);

	UString& GetOnStopAction() { return m_OnStopAction; }
	void SetOnStopAction(const UString& action);
	void SetOnStopAction(UINT index);

	bool GetFullScreenMode() { return m_FullScreenMode; }
	void SetFullScreenMode(bool mode);

	bool GetProcessListMode() { return m_ProcessListMode; }
	void SetProcessListMode(bool mode);

	UString& GetProcessList() { return m_ProcessListOriginal; }
	void SetProcessList(const UString& list);

	void ChangeStateManual(bool disable);
	void ForceExit();

	void ValidateActions();

	bool HasBangOverride(LPCWSTR str);

	static const std::vector<LPCWSTR>& GetBangOverrideList();

private:
	enum class State : UINT
	{
		Disabled = 0,
		Enabled,
		LayoutEnabled,
		ForcedExit = 999
	};

	GameMode();
	~GameMode();

	GameMode(const GameMode& other) = delete;
	GameMode& operator=(GameMode other) = delete;

	void StartTimer();
	void StopTimer();

	void SetSettings(const UString& onStart, const UString& onStop, bool fullScreenMode,
		bool processListMode, UString processList, bool init = false);
	void ReadSettings();
	void WriteSettings();

	void EnterGameMode();
	void ExitGameMode(bool force = false);

	void LoadLayout(const UString& layout);

	State m_State;

	UString m_OnStartAction;
	UString m_OnStopAction;
	bool m_FullScreenMode;
	bool m_ProcessListMode;
	std::vector<UString> m_ProcessList;
	UString m_ProcessListOriginal;

	static const UINT s_TimerInterval;
	static const UINT_PTR s_TimerEventID;
};

// Convenience function.
inline GameMode& GetGameMode() { return GameMode::GetInstance(); }
