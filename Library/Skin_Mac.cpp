// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "Skin.h"
#include "Logger.h"
#include "Meter.h"
#include "MeterTextEdit.h"
#include "../Common/ScopedFunction.h"
#include "Measure.h"
#include "../Common/StringParser.h"
#include "../Common/StringUtil.h"
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <unordered_map>

std::unique_ptr<Skin> Skin::Load(const UString& filename)
{
	std::unique_ptr<Skin> skin(new Skin());
	skin->m_SkinPath = filename;
	const auto directory = std::filesystem::path(filename).parent_path();
	auto resources = directory / "@Resources";
	for (auto path = directory; !path.empty(); path = path.parent_path())
	{
		std::error_code error;
		if (std::filesystem::is_directory(path / "@Resources", error))
		{
			resources = path / "@Resources";
			break;
		}
		if (path == path.root_path()) break;
	}
	skin->m_ResourcesPath = resources.u16string() + USTR('/');
	skin->m_Parser.Initialize(filename, skin.get());
	skin->ReadOptions();
	return skin;
}

void Skin::ReadOptions()
{
	auto settings = m_Parser.GetOptionReader(USTR("Rainmeter"), IniNameRegistry::InternSection<"Rainmeter">());
	m_Parser.SetSyntaxVersion(settings.ReadInt<"SyntaxVersion">(1));
	m_DefaultUpdateDivider = settings.ReadInt<"DefaultUpdateDivider">(1);
	m_UpdateInterval = settings.ReadInt<"Update">(1000);
	m_TransitionUpdate = std::max(1, settings.ReadInt<"TransitionUpdate">(100));
	if (m_UpdateInterval == 0) m_UpdateInterval = 1000;
	m_Mouse.ReadOptions(m_Parser, settings, true);
	m_Canvas.SetAccurateText(settings.ReadBool<"AccurateText">(true));
	m_FontCollection.reset(m_Canvas.CreateFontCollection());
	std::vector<UString> fontFiles;

	std::error_code error;
	for (std::filesystem::directory_iterator it(std::filesystem::path(m_ResourcesPath) / "Fonts", error), end; !error && it != end; it.increment(error))
	{
		if (it->is_regular_file(error)) fontFiles.push_back(it->path().u16string());
	}
	for (int i = 1; ; ++i)
	{
		UString file = settings.ReadString(i == 1 ? USTR("LocalFont") : USTR("LocalFont") + ToUString(i));
		if (file.empty()) break;
		std::replace(file.begin(), file.end(), USTR('\\'), USTR('/'));
		fontFiles.push_back((std::filesystem::path(m_SkinPath).parent_path() / std::filesystem::path(file)).u16string());
	}

	for (const auto& file : fontFiles)
	{
		if (!m_FontCollection->AddFile(file.c_str()))
		{
			LogWarningF(this, USTR("Unable to load font: %ls"), file.c_str());
		}
	}

	for (const auto& sectionName : m_Parser.GetSectionNames())
	{
		const auto section = IniNameRegistry::InternSection(sectionName);
		auto reader = m_Parser.GetOptionReader(sectionName, section);
		const auto measureType = reader.ReadString<"Measure">();
		if (!measureType.empty())
		{
			std::unique_ptr<Measure> measure(Measure::Create(measureType.c_str(), this, sectionName.c_str()));
			if (measure)
			{
				m_Parser.AddSection(measure.get());
				m_Measures.push_back(std::move(measure));
			}
			continue;
		}

		const auto meterType = reader.ReadString<"Meter">();
		if (meterType.empty()) continue;
		std::unique_ptr<Meter> meter(Meter::Create(meterType.c_str(), this, sectionName.c_str()));
		if (meter)
		{
			m_Parser.AddSection(meter.get());
			m_Meters.push_back(std::move(meter));
		}
	}

	for (const auto& meter : m_Meters)
	{
		auto reader = m_Parser.GetInheritableOptionReader(meter.get(), true);
		meter->ReadContainerOptions(reader);
	}
	UpdateRelativeMeters();

	for (const auto& measure : m_Measures) measure->ReadOptions(m_Parser, false);
	for (const auto& meter : m_Meters)
	{
		meter->ReadOptions(m_Parser, true);
		meter->Initialize();
	}
	UpdateRelativeMeters();
	for (const auto& measure : m_Measures) measure->Initialize();
}

Skin::~Skin() = default;

void Skin::Update()
{
	++m_UpdateCounter;
	UpdateRelativeMeters();

	for (const auto& measure : m_Measures)
	{
		UpdateMeasure(measure.get(), m_FirstUpdate);
	}

	for (const auto& meter : m_Meters)
	{
		if (UpdateMeterValue(meter.get(), m_FirstUpdate)) RequestWindowSizeCheck();
	}
	m_FirstUpdate = false;
}

void Skin::MakePathAbsolute(UString& path)
{
	if (path.empty()) return;
	std::replace(path.begin(), path.end(), USTR('\\'), USTR('/'));
	path = (std::filesystem::path(m_SkinPath).parent_path() / std::filesystem::path(path)).u16string();
}

bool Skin::HasActiveTransition() const
{
	return std::any_of(m_Meters.begin(), m_Meters.end(), [](const auto& meter)
	{
		return !meter->IsHidden() && meter->HasActiveTransition();
	});
}

void Skin::SetDpiScale(float scale)
{
	m_DpiScale = std::isfinite(scale) && scale > 0.0f ? scale : 1.0f;
	m_Canvas.SetDpiScale(m_DpiScale);
}

int Skin::LogicalToPhysical(int value) const
{
	return (int)std::ceil(std::max(0, value) * m_DpiScale);
}

Gfx::Size Skin::GetSize()
{
	if (m_WindowSizeDirty)
	{
		m_Size = { 1, 1 };
		for (const auto& meter : m_Meters)
		{
			if (meter->IsContained() || meter->IsHidden()) continue;
			m_Size.width = std::max(m_Size.width, (float)(meter->GetX() + meter->GetW()));
			m_Size.height = std::max(m_Size.height, (float)(meter->GetY() + meter->GetH()));
		}
		m_WindowSizeDirty = false;
	}
	return m_Size;
}

void Skin::Draw()
{
	for (const auto& ptr : m_Meters)
	{
		Meter* meter = ptr.get();
		if (meter->IsContained() || meter->IsHidden()) continue;
		if (!meter->IsContainer())
		{
			m_Canvas.SetTransform(meter->GetTransformationMatrix());
			meter->Draw(m_Canvas);
			m_Canvas.ResetTransform();
			continue;
		}

		if (meter->GetW() <= 0 || meter->GetH() <= 0) continue;
		if (!DrawContainerTextures(meter)) continue;

		m_Canvas.ResetTarget();
		auto content = meter->GetContainerContentTexture();
		auto mask = meter->GetContainerTexture();
		m_Canvas.DrawMaskedTexture(*content, *mask, { (float)meter->GetX(), (float)meter->GetY() });
	}
}

namespace {

bool HitTestMeter(Meter& meter, int x, int y)
{
	for (Meter* parent = &meter; parent; parent = parent->GetContainerMeter())
	{
		if (parent->IsHidden()) return false;
	}

	return meter.HitTest(x, y);
}

}  // namespace

bool Skin::HitTest(int x, int y)
{
	const auto size = GetSize();
	return x >= 0 && y >= 0 && x < size.width && y < size.height;
}

bool Skin::HasMouseActions() const
{
	if (m_Mouse.HasEnabledAction(MOUSEACTION_ALL)) return true;
	return std::any_of(m_Meters.begin(), m_Meters.end(), [](const auto& meter)
	{
		return meter->GetMouse().HasEnabledAction(MOUSEACTION_ALL) ||
			(meter->GetTypeID() == TypeID<MeterTextEdit>() && ((MeterTextEdit*)meter.get())->AcceptsInput());
	});
}

bool Skin::ExecuteMouseAction(const Mouse& mouse, MOUSEACTION action, Section* section)
{
	UString command;
	if (!mouse.GetActionCommand(action, command) || command.empty()) return false;
	ExecuteActionCommand(command, section);
	return true;
}

bool Skin::DoMouseAction(int x, int y, MOUSEACTION action)
{
	m_MousePosition = { x, y };
	if (!HitTest(x, y)) return false;
	for (auto it = m_Meters.rbegin(); it != m_Meters.rend(); ++it)
	{
		auto& meter = **it;
		if (HitTestMeter(meter, x, y) && ExecuteMouseAction(meter.GetMouse(), action, &meter))
		{
			return true;
		}
	}

	return ExecuteMouseAction(m_Mouse, action);
}

void Skin::UpdateMousePosition(int x, int y, bool inside)
{
	m_MousePosition = { x, y };
	inside = inside && HitTest(x, y);
	for (auto it = m_Meters.rbegin(); it != m_Meters.rend(); ++it)
	{
		auto& meter = **it;
		if (meter.IsMouseOver() && (!inside || !HitTestMeter(meter, x, y)))
		{
			meter.SetMouseOver(false);
			ExecuteMouseAction(meter.GetMouse(), MOUSE_LEAVE, &meter);
		}
	}

	if (m_MouseOver != inside)
	{
		m_MouseOver = inside;
		ExecuteMouseAction(m_Mouse, inside ? MOUSE_OVER : MOUSE_LEAVE);
	}

	if (!inside) return;
	for (auto it = m_Meters.rbegin(); it != m_Meters.rend(); ++it)
	{
		auto& meter = **it;
		if (!meter.IsMouseOver() && HitTestMeter(meter, x, y))
		{
			meter.SetMouseOver(true);
			ExecuteMouseAction(meter.GetMouse(), MOUSE_OVER, &meter);
		}
	}
}

MOUSECURSOR Skin::GetMouseCursor(int x, int y)
{
	for (auto it = m_Meters.rbegin(); it != m_Meters.rend(); ++it)
	{
		auto& meter = **it;
		const auto& mouse = meter.GetMouse();
		if (HitTestMeter(meter, x, y) && meter.GetTypeID() == TypeID<MeterTextEdit>() && ((MeterTextEdit&)meter).AcceptsInput())
		{
			return MOUSECURSOR_TEXT;
		}

		if (HitTestMeter(meter, x, y) && mouse.HasButtonAction())
		{
			return mouse.GetCursorState() && mouse.HasEnabledAction(MOUSEACTION_BUTTON) ?
				mouse.GetCursorType() : MOUSECURSOR_ARROW;
		}
	}

	return m_Mouse.GetCursorState() && m_Mouse.HasEnabledAction(MOUSEACTION_BUTTON) ?
		m_Mouse.GetCursorType() : MOUSECURSOR_ARROW;
}

MeterTextEdit* Skin::GetInputMeterAt(int x, int y, MOUSEACTION actions)
{
	if (!HitTest(x, y)) return nullptr;

	for (auto it = m_Meters.rbegin(); it != m_Meters.rend(); ++it)
	{
		Meter& meter = **it;
		if (!HitTestMeter(meter, x, y)) continue;

		if (meter.GetTypeID() == TypeID<MeterTextEdit>())
		{
			auto* edit = (MeterTextEdit*)&meter;
			if (edit->AcceptsInput()) return edit;
			continue;
		}

		if (meter.GetMouse().HasEnabledAction(actions)) return nullptr;
	}

	return nullptr;
}

bool Skin::SetInputFocus(MeterTextEdit* meter, UString* dismissCommand)
{
	if (m_InputFocusMeter == meter) return false;

	if (m_InputFocusMeter)
	{
		if (dismissCommand) m_InputFocusMeter->HandleDismiss(*dismissCommand);
		m_InputFocusMeter->SetFocus(false);
	}

	m_InputFocusMeter = meter;
	if (meter) meter->SetFocus(true);
	RequestWindowSizeCheck();
	return true;
}

void Skin::DismissInputFocus()
{
	if (!m_InputFocusMeter) return;

	MeterTextEdit* outgoing = m_InputFocusMeter;
	UString command;
	SetInputFocus(nullptr, &command);
	if (!command.empty()) ExecuteActionCommand(command, outgoing);
}

bool Skin::BeginTextSelection(int x, int y, bool extend, int clickCount)
{
	auto* meter = GetInputMeterAt(x, y);
	if (!meter)
	{
		DismissInputFocus();
		return false;
	}

	meter->SetCaretFromPoint(x, y, extend && meter == m_InputFocusMeter);
	if (clickCount == 2) meter->SelectWordAtCaret();
	if (clickCount >= 3) meter->SelectLineAtCaret();

	auto* outgoing = m_InputFocusMeter;
	UString dismissCommand;
	if (SetInputFocus(meter, &dismissCommand))
	{
		const UString focusCommand = meter->GetOnFocusAction();
		if (!dismissCommand.empty()) ExecuteActionCommand(dismissCommand, outgoing);
		if (!focusCommand.empty()) ExecuteActionCommand(focusCommand, meter);
	}

	return true;
}

void Skin::ExtendTextSelection(int x, int y)
{
	if (m_InputFocusMeter) m_InputFocusMeter->SetCaretFromPoint(x, y, true);
}

bool Skin::HandleTextKey(InputUtil::Key key, bool ctrl, bool shift)
{
	if (!m_InputFocusMeter) return false;

	if (key == InputUtil::Key::Escape)
	{
		DismissInputFocus();
		return true;
	}

	if (!shift && m_InputFocusMeter->IsSubmitKey(key))
	{
		m_InputFocusMeter->Submit();
		return true;
	}

	if (!m_InputFocusMeter->HandleKeyDown(key, ctrl, shift)) return false;
	RequestWindowSizeCheck();
	return true;
}

bool Skin::HandleTextInput(const UString& text)
{
	if (!m_InputFocusMeter || !m_InputFocusMeter->HandleText(text)) return false;

	RequestWindowSizeCheck();
	return true;
}

void Skin::ExecuteActionCommand(UStringView command, Section* section)
{
	Section* previous = std::exchange(m_CurrentSection, section);
	auto restore = Scoped([&] { m_CurrentSection = previous; });
	ExecuteCommand(command);
}

// Implemented in SkinView_Mac.mm using NSWorkspace.
void OpenMouseActionTarget(const UString& target, const UString& skinPath);

void Skin::ExecuteCommand(UStringView command)
{
	StringParser parser(command);
	parser.ConsumeWhitespace();
	command = parser.Remaining();
	if (command.empty()) return;

	if (command.front() == USTR('['))
	{
		size_t start = 0;
		int depth = 0;
		for (size_t i = 0; i < command.size(); ++i)
		{
			if (command[i] == USTR('['))
			{
				if (depth++ == 0) start = i + 1;
			}
			else if (command[i] == USTR(']') && depth > 0 && --depth == 0)
			{
				ExecuteCommand(command.substr(start, i - start));
			}
		}
		return;
	}

	if (!parser.Consume(USTR('!')))
	{
		UString target(command);
		m_Parser.ReplaceVariables(target);
		m_Parser.ReplaceMeasures(target);
		if (target.size() >= 2 && target.front() == USTR('"') && target.back() == USTR('"'))
		{
			target = target.substr(1, target.size() - 2);
		}

		if (!target.empty()) OpenMouseActionTarget(target, m_SkinPath);
		return;
	}

	if (parser.Consume(USTR("Execute"), StringParser::SkipWhitespace))
	{
		if (parser.Remaining().starts_with(USTR('['))) ExecuteCommand(parser.Remaining());
		return;
	}

	parser.Consume(USTR("Rainmeter"));
	const auto bang = parser.ConsumeUntilOrRest(USTR(" \t"), StringParser::SkipWhitespace);
	std::vector<UString> args;
	while (!parser.IsConsumed())
	{
		const auto arg = parser.ConsumeUntilOrRest(USTR(" \t"), (StringParser::Option)(StringParser::SkipWhitespace | StringParser::SkipQuoted));
		UString value(arg);
		if (value.size() >= 6 && value.starts_with(USTR("\"\"\"")) && value.ends_with(USTR("\"\"\"")))
		{
			value = value.substr(3, value.size() - 6);
		}
		else if (value.size() >= 2 && value.front() == USTR('"') && value.back() == USTR('"'))
		{
			value = value.substr(1, value.size() - 2);
		}

		m_Parser.ReplaceVariables(value);
		m_Parser.ReplaceMeasures(value);
		args.push_back(std::move(value));
	}

	auto is = [&](UStringView name) { return StringUtil::EqualsIgnoreCase(bang, name); };
	if (is(USTR("SetVariable")) && args.size() == 2)
	{
		m_Parser.SetVariable(args[0], args[1]);
	}
	else if (is(USTR("SetOption")) && args.size() == 3)
	{
		m_Parser.SetValue(args[0], args[1], args[2]);
		if (auto section = m_Parser.GetSection(args[0]))
		{
			section->ReadOptions(m_Parser, section->GetBaseTypeID() == TypeID<Meter>());
		}
		else if (StringUtil::EqualsIgnoreCase(args[0], USTR("Rainmeter")))
		{
			auto reader = m_Parser.GetOptionReader(USTR("Rainmeter"), IniNameRegistry::InternSection<"Rainmeter">());
			m_Mouse.ReadOptions(m_Parser, reader, true);
		}
	}
	else if (is(USTR("UpdateMeter")) && args.size() == 1)
	{
		for (auto& meter : m_Meters)
		{
			if (args[0] == USTR("*") || StringUtil::EqualsIgnoreCase(args[0], meter->GetName()))
			{
				if (meter->HasDynamicVariables()) meter->ReadOptions(m_Parser, true);
				meter->ResetUpdateCounter();
				meter->Update();
				RequestWindowSizeCheck();
			}
		}
	}
	else if (is(USTR("UpdateMeasure")) && args.size() == 1)
	{
		for (auto& measure : m_Measures)
		{
			if (args[0] == USTR("*") || StringUtil::EqualsIgnoreCase(args[0], measure->GetName()))
			{
				if (measure->HasDynamicVariables()) measure->ReadOptions(m_Parser, false);
				measure->ResetUpdateCounter();
				measure->Update();
			}
		}
	}
	else if (is(USTR("Update")) && args.empty())
	{
		Update();
	}
	else if (is(USTR("Redraw")) && args.empty())
	{
		RequestWindowSizeCheck();
	}
	else if (is(USTR("Refresh")) && args.empty())
	{
		m_RefreshRequested = true;
	}
	else if (args.size() == 1 && (is(USTR("ShowMeter")) || is(USTR("HideMeter")) || is(USTR("ToggleMeter"))))
	{
		for (auto& meter : m_Meters)
		{
			if (args[0] != USTR("*") && !StringUtil::EqualsIgnoreCase(args[0], meter->GetName())) continue;
			if (is(USTR("ShowMeter")) || (is(USTR("ToggleMeter")) && meter->IsHidden()))
			{
				meter->Show();
			}
			else
			{
				meter->Hide();
			}
		}
	}
	else if (args.size() == 2 && (is(USTR("DisableMouseAction")) || is(USTR("EnableMouseAction")) ||
		is(USTR("ClearMouseAction")) || is(USTR("ToggleMouseAction"))))
	{
		void (Mouse::*change)(const UString&) = &Mouse::ToggleMouseAction;
		if (is(USTR("DisableMouseAction"))) change = &Mouse::DisableMouseAction;
		if (is(USTR("EnableMouseAction"))) change = &Mouse::EnableMouseAction;
		if (is(USTR("ClearMouseAction"))) change = &Mouse::ClearMouseAction;

		if (StringUtil::EqualsIgnoreCase(args[0], USTR("Rainmeter"))) (m_Mouse.*change)(args[1]);
		for (auto& meter : m_Meters)
		{
			if (args[0] == USTR("*") || StringUtil::EqualsIgnoreCase(args[0], meter->GetName()))
			{
				(meter->GetMouse().*change)(args[1]);
			}
		}
	}
	else if (is(USTR("TextEdit:Dismiss")) && args.empty())
	{
		DismissInputFocus();
	}
	else if (StringUtil::EqualsIgnoreCase(bang.substr(0, 9), USTR("TextEdit:")) && !args.empty())
	{
		auto* meter = GetMeter(args[0]);
		if (!meter || meter->GetTypeID() != TypeID<MeterTextEdit>()) return;

		auto* edit = (MeterTextEdit*)meter;
		const auto readInt = [&](size_t index)
		{
			return StringParser(args[index]).ConsumeRestInt();
		};

		if (is(USTR("TextEdit:Focus")) && args.size() == 1) edit->FocusBang();
		else if (is(USTR("TextEdit:Submit")) && args.size() == 1) edit->Submit();
		else if (is(USTR("TextEdit:Select")) && (args.size() == 2 || args.size() == 3))
		{
			const auto index = readInt(1);
			const auto length = args.size() == 3 ? readInt(2) : std::optional<int>(-1);
			if (index && length) edit->SelectBang(*index, *length);
		}
		else if (is(USTR("TextEdit:SelectAll")) && args.size() == 1) edit->SelectAllBang();
		else if (is(USTR("TextEdit:SetText")) && args.size() == 2) edit->SetTextBang(args[1].c_str());
		else if (is(USTR("TextEdit:ScrollByLine")) && args.size() == 2)
		{
			if (const auto lines = readInt(1)) edit->ScrollByLineBang(*lines);
		}
		else if (is(USTR("TextEdit:ResetScroll")) && args.size() == 1) edit->ResetScroll();
		else if (is(USTR("TextEdit:Clear")) && args.size() == 1) edit->ClearBang();
		else if (is(USTR("TextEdit:Reset")) && args.size() == 1) edit->ResetBang();
		else
		{
			LogWarningF(this, USTR("Unsupported or invalid bang: %ls"), UString(bang).c_str());
		}

		RequestWindowSizeCheck();
	}
	else if (is(USTR("Log")) && !args.empty())
	{
		LogNoticeF(this, USTR("%ls"), args[0].c_str());
	}
	else
	{
		LogWarningF(this, USTR("Unsupported or invalid bang: %ls"), UString(bang).c_str());
	}
}
