// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "../Common/InputUtil.h"
#include "../Common/MathParser.h"
#include "../Common/Gfx/Canvas.h"
#include "ConfigParser.h"
#include "Mouse.h"
#include <memory>
#include <utility>
#include <string>
#include <string_view>
#include <vector>

class Measure;
class Meter;
class MeterTextEdit;

class Skin
{
public:
	static std::unique_ptr<Skin> Load(const UString& filename);
	~Skin();
	Skin(const Skin&) = delete;
	Skin& operator=(const Skin&) = delete;

	void Update();
	const UString& GetSkinPath() const { return m_SkinPath; }
	UString GetFileName() const { return m_SkinPath.substr(m_SkinPath.find_last_of(USTR('/')) + 1); }
	Measure* GetMeasure(UStringView name) { return m_Parser.GetMeasure(name); }

	ConfigParser& GetParser() { return m_Parser; }
	const MathParser& GetMathParser() const { return m_MathParser; }
	Section* GetCurrentSection() { return m_CurrentSection; }
	int GetDefaultUpdateDivider() const { return m_DefaultUpdateDivider; }
	int GetUpdateCounter() const { return m_UpdateCounter; }
	int GetUpdateInterval() const { return m_UpdateInterval; }
	int GetSyntaxVersion() const { return m_Parser.GetSyntaxVersion(); }
	int GetTransitionUpdate() const { return m_TransitionUpdate; }
	bool HasActiveTransition() const;
	void MakePathAbsolute(UString& path);
	const UString& GetResourcesPath() const { return m_ResourcesPath; }
	const std::vector<std::unique_ptr<Meter>>& GetMeters() const { return m_Meters; }
	Meter* GetMeter(UStringView name) { return m_Parser.GetMeter(name); }
	Gfx::Canvas& GetCanvas() { return m_Canvas; }
	Gfx::FontCollection* GetFontCollection() { return m_FontCollection.get(); }
	void SetDpiScale(float scale);
	int LogicalToPhysical(int value) const;
	void RequestWindowSizeCheck(bool = false) { m_WindowSizeDirty = true; }
	void OnMeterBoundsChanged() { RequestWindowSizeCheck(); }
	void ResetRelativeMeters() { m_ResetRelativeMeters = true; RequestWindowSizeCheck(); }
	Gfx::Size GetSize();
	int GetW() { return (int)GetSize().width; }
	int GetH() { return (int)GetSize().height; }
	void Draw();
	const Mouse& GetMouse() const { return m_Mouse; }
	POINT GetMousePosition() const { return m_MousePosition; }
	bool DoMouseAction(int x, int y, MOUSEACTION action);
	void UpdateMousePosition(int x, int y, bool inside);
	MOUSECURSOR GetMouseCursor(int x, int y);
	bool HasMouseActions() const;
	MeterTextEdit* GetInputMeterAt(int x, int y, MOUSEACTION actions = MOUSE_LMB_DOWN);
	MeterTextEdit* GetInputFocusMeter() const { return m_InputFocusMeter; }
	bool SetInputFocus(MeterTextEdit* meter, UString* dismissCommand = nullptr);
	bool ClearInputFocus(MeterTextEdit* meter) { return m_InputFocusMeter == meter && SetInputFocus(nullptr); }
	void DismissInputFocus();
	bool BeginTextSelection(int x, int y, bool extend, int clickCount);
	void ExtendTextSelection(int x, int y);
	bool HandleTextKey(InputUtil::Key key, bool ctrl, bool shift);
	bool HandleTextInput(const UString& text);
	void ExecuteActionCommand(UStringView command, Section* section);
	bool TakeRefreshRequest() { return std::exchange(m_RefreshRequested, false); }

private:
	Skin() = default;
	void ReadOptions();
	void UpdateRelativeMeters();
	bool UpdateMeterValue(Meter* meter, bool force);
	bool DrawContainerTextures(Meter* container);
	bool UpdateMeasure(Measure* measure, bool force);
	void ExecuteCommand(UStringView command);
	bool ExecuteMouseAction(const Mouse& mouse, MOUSEACTION action, Section* section = nullptr);
	bool HitTest(int x, int y);

	ConfigParser m_Parser;
	MathParser m_MathParser;
	Mouse m_Mouse{ this };
	POINT m_MousePosition{};
	bool m_MouseOver = false;
	Section* m_CurrentSection = nullptr;
	MeterTextEdit* m_InputFocusMeter = nullptr;
	bool m_RefreshRequested = false;
	int m_DefaultUpdateDivider;
	int m_UpdateInterval;
	int m_TransitionUpdate;
	Gfx::Canvas m_Canvas;
	std::unique_ptr<Gfx::FontCollection> m_FontCollection;
	float m_DpiScale = 1.0f;
	bool m_WindowSizeDirty = true;
	bool m_ResetRelativeMeters = true;
	Gfx::Size m_Size{ 1, 1 };
	UString m_ResourcesPath;
	bool m_FirstUpdate = true;
	int m_UpdateCounter = 0;
	std::vector<std::unique_ptr<Measure>> m_Measures;
	std::vector<std::unique_ptr<Meter>> m_Meters;
	UString m_SkinPath;
};
