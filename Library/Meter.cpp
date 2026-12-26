// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Meter.h"
#include "MeterBitmap.h"
#include "MeterBar.h"
#include "MeterHistogram.h"
#include "MeterString.h"
#include "MeterTextEdit.h"
#include "MeterImage.h"
#include "MeterSvg.h"
#include "MeterLine.h"
#include "MeterRoundLine.h"
#include "MeterRotator.h"
#include "MeterButton.h"
#include "MeterShape.h"
#include "Measure.h"
#include "Rainmeter.h"
#include "../Common/Gfx/Canvas.h"
#include "../Common/StringParser.h"
#include "../Common/StringUtil.h"
#include "../Common/WindowsTheme.h"

Meter::Meter(Skin* skin, const WCHAR* name) : Section(skin, name),
	m_X(),
	m_Y(),
	m_W(0),
	m_H(0),
	m_Hidden(false),
	m_WDefined(false),
	m_HDefined(false),
	m_RelativeMeter(),
	m_Transformation(Gfx::Transform::Identity()),
	m_ToolTipDisabled(false),
	m_Mouse(skin, this),
	m_MouseOver(false),
	m_RelativeX(POSITION_ABSOLUTE),
	m_RelativeY(POSITION_ABSOLUTE),
	m_RelativeYToBounds(false),
	m_SolidBevel(BEVELTYPE_NONE),
	m_BevelColor(Gfx::Color{}),
	m_BevelColor2(Gfx::Color{}),
	m_SolidAngle(),
	m_Padding(),
	m_AntiAlias(false),
	m_Initialized(false),
	m_ContainerMeter(nullptr),
	m_SolidColor(Gfx::Color{}),
	m_SolidColor2(Gfx::Color{})
{
}

Meter::~Meter()
{
}

// Initializes the meter. Usually this method is overwritten by the inherited
// classes, which load bitmaps and such things during initialization.
void Meter::Initialize()
{
	m_Initialized = true;
}

void Meter::InvalidateDeviceResources()
{
	if (!m_Container) return;

	m_Container->texture->InvalidateDeviceResources();
	m_Container->contentTexture->InvalidateDeviceResources();
}

int Meter::GetX(bool abs)
{
	int containerOffset = 0;
	if (m_ContainerMeter)
	{
		containerOffset = m_ContainerMeter->GetX(true);
	}

	if (m_RelativeX != POSITION_ABSOLUTE && m_RelativeMeter)
	{
		if (m_RelativeX == POSITION_RELATIVE_TL)
		{
			return m_RelativeMeter->GetX(true) + m_X;
		}
		else
		{
			return m_RelativeMeter->GetX(true) + m_RelativeMeter->GetW() + m_X;
		}
	}

	return containerOffset + m_X;
}

int Meter::GetY(bool abs)
{
	int containerOffset = 0;
	if (m_ContainerMeter)
	{
		containerOffset = m_ContainerMeter->GetY(true);
	}

	if (m_RelativeY != POSITION_ABSOLUTE && m_RelativeMeter)
	{
		if (m_RelativeY == POSITION_RELATIVE_TL)
		{
			return m_RelativeMeter->GetY(true) + m_Y;
		}
		else
		{
			// Legacy R offsets start from the previous meter's anchor plus its height.
			const int previousY = m_RelativeMeter->GetY(!m_RelativeYToBounds);
			return previousY + m_RelativeMeter->GetH() + m_Y;
		}
	}

	return containerOffset + m_Y;
}

void Meter::SetX(int x)
{
	m_X = x;
	m_RelativeX = POSITION_ABSOLUTE;

	WCHAR buffer[16] = { 0 };
	_itow_s(x, buffer, 10);
	m_Skin->GetParser().SetValue(m_ID, IniNameRegistry::InternOption<"X">(), buffer);
}

void Meter::SetY(int y)
{
	m_Y = y;
	m_RelativeY = POSITION_ABSOLUTE;

	WCHAR buffer[16] = { 0 };
	_itow_s(y, buffer, 10);
	m_Skin->GetParser().SetValue(m_ID, IniNameRegistry::InternOption<"Y">(), buffer);
}

RECT Meter::GetMeterRect()
{
	int x = GetX();
	int y = GetY();
	return { x, y, x + m_W, y + m_H };
}

void Meter::SetW(int w)
{
	m_W = w;
	m_WDefined = true;

	WCHAR buffer[16] = { 0 };
	_itow_s(w - GetWidthPadding(), buffer, 10);
	m_Skin->GetParser().SetValue(m_ID, IniNameRegistry::InternOption<"W">(), buffer);

	m_Skin->RequestWindowSizeCheck();
}

void Meter::SetH(int h)
{
	m_H = h;
	m_HDefined = true;

	WCHAR buffer[16] = { 0 };
	_itow_s(h - GetHeightPadding(), buffer, 10);
	m_Skin->GetParser().SetValue(m_ID, IniNameRegistry::InternOption<"H">(), buffer);

	m_Skin->RequestWindowSizeCheck();
}

Gfx::Rect Meter::GetMeterRectPadding()
{
	RECT rect = GetMeterRect();
	return Gfx::Rect(
		rect.left + m_Padding.left,
		rect.top + m_Padding.top,
		rect.right + m_Padding.left - m_Padding.right,
		rect.bottom + m_Padding.top - m_Padding.bottom);
}

bool Meter::GetMeterVisibleRect(RECT& rect)
{
	rect = GetMeterRect();
	if (!m_ContainerMeter) return true;

	const RECT cRect = m_ContainerMeter->GetMeterRect();
	RECT dest = { 0 };
	if (IntersectRect(&dest, &rect, &cRect))
	{
		rect = dest;
		return true;
	}
	return false;
}

// Checks if the given point is inside the meter.
// This function doesn't check Hidden state, so check it before calling this function if needed.
bool Meter::HitTest(int x, int y)
{
	if (!HitTestContainer(x, y))
	{
		return false;
	}

	int p;
	return (x >= (p = GetX()) && x < p + m_W && y >= (p = GetY()) && y < p + m_H);
}

void Meter::AddContainerItem(Meter* item)
{
	if (!m_Container)
	{
		m_Container = std::make_unique<ContainerData>();

		const auto width = (UINT)m_Skin->LogicalToPhysical(GetW());
		const auto height = (UINT)m_Skin->LogicalToPhysical(GetH());
		m_Container->texture = std::make_unique<Gfx::RenderTexture>(m_Skin->GetCanvas(), width, height);
		m_Container->contentTexture = std::make_unique<Gfx::RenderTexture>(m_Skin->GetCanvas(), width, height);
	}

	m_Container->items.push_back(item);
	m_Skin->ResetRelativeMeters();
}

void Meter::RemoveContainerItem(Meter* item)
{
	if (!m_Container) return;

	auto& items = m_Container->items;
	items.erase(std::remove(items.begin(), items.end(), item));
	if (items.empty())
	{
		m_Container.reset();
	}

	m_Skin->ResetRelativeMeters();
}

void Meter::ResizeContainerTextures()
{
	if (!m_Container) return;

	const auto width = (UINT)m_Skin->LogicalToPhysical(GetW());
	const auto height = (UINT)m_Skin->LogicalToPhysical(GetH());
	m_Container->texture->Resize(m_Skin->GetCanvas(), width, height);
	m_Container->contentTexture->Resize(m_Skin->GetCanvas(), width, height);
}

void Meter::Show()
{
	if (m_Hidden) m_Skin->InvalidateToolTips();
	m_Hidden = false;

	// Change the option as well to avoid reset in ReadOptions().
	m_Skin->GetParser().SetValue(m_ID, IniNameRegistry::InternOption<"Hidden">(), USTR("0"));

	HWND tooltip = GetToolTipWindow();
	if (tooltip && !m_ToolTip->hidden)
	{
		SendMessage(tooltip, TTM_ACTIVATE, TRUE, 0);
	}
}

void Meter::Hide()
{
	if (!m_Hidden) m_Skin->InvalidateToolTips();
	m_Hidden = true;

	// Change the option as well to avoid reset in ReadOptions().
	m_Skin->GetParser().SetValue(m_ID, IniNameRegistry::InternOption<"Hidden">(), USTR("1"));

	HWND tooltip = GetToolTipWindow();
	if (tooltip)
	{
		SendMessage(tooltip, TTM_ACTIVATE, FALSE, 0);
	}
}

// Read the common options specified in the ini file. The inherited classes must
// call this base implementation if they overwrite this method.
void Meter::ReadOptions(ConfigParser::OptionReader& reader)
{
	auto& parser = m_Skin->GetParser();
	Section::ReadOptions(reader);

	BindMeasures(reader);

	int oldX = m_X;
	UStringView x = reader.ReadString<"X">(USTR("0"));
	if (!x.empty())
	{
		WCHAR lastChar = x.back();
		if (lastChar == USTR('r'))
		{
			m_RelativeX = POSITION_RELATIVE_TL;
			x.remove_suffix(1);
		}
		else if (lastChar == USTR('R'))
		{
			m_RelativeX = POSITION_RELATIVE_BR;
			x.remove_suffix(1);
		}
		else
		{
			m_RelativeX = POSITION_ABSOLUTE;
		}

		m_X = parser.ParseInt(x, 0);
	}
	else
	{
		m_X = 0;
		m_RelativeX = POSITION_ABSOLUTE;
	}

	int oldY = m_Y;
	UStringView y = reader.ReadString<"Y">(USTR("0"));
	if (!y.empty())
	{
		WCHAR lastChar = y.back();
		if (lastChar == USTR('r'))
		{
			m_RelativeY = POSITION_RELATIVE_TL;
			y.remove_suffix(1);
		}
		else if (lastChar == USTR('R'))
		{
			m_RelativeY = POSITION_RELATIVE_BR;
			y.remove_suffix(1);
		}
		else
		{
			m_RelativeY = POSITION_ABSOLUTE;
		}

		m_Y = parser.ParseInt(y, 0);
	}
	else
	{
		m_Y = 0;
		m_RelativeY = POSITION_ABSOLUTE;
	}

	// m_W and m_H hold the size with the padding already added, so the padding that is in them is
	// needed to get back to the base size below.
	const int oldWidthPadding = GetWidthPadding();
	const int oldHeightPadding = GetHeightPadding();

	static const Gfx::Rect defPadding = Gfx::Rect(0.0f, 0.0f, 0.0f, 0.0f);
	m_Padding = reader.ReadRect<"Padding">(defPadding);

	const bool oldWDefined = m_WDefined;

	const int w = reader.ReadInt<"W">(m_W - oldWidthPadding);
	m_WDefined = reader.GetLastValueDefined();

	// Meters that size themselves to their content add the padding when they do so, so only the
	// size that comes from the option is padded here.
	if (IsFixedSize(true)) m_W = w + GetWidthPadding();
	if (!m_WDefined && oldWDefined && IsFixedSize())
	{
		m_W = 0;
	}

	const bool oldHDefined = m_HDefined;

	const int h = reader.ReadInt<"H">(m_H - oldHeightPadding);
	m_HDefined = reader.GetLastValueDefined();

	if (IsFixedSize(true)) m_H = h + GetHeightPadding();
	if (!m_HDefined && oldHDefined && IsFixedSize())
	{
		m_H = 0;
	}

	bool oldHidden = m_Hidden;
	m_Hidden = reader.ReadBool<"Hidden">(false);
	if (oldHidden != m_Hidden) m_Skin->InvalidateToolTips();

	const bool oldRelativeYToBounds = m_RelativeYToBounds;
	m_RelativeYToBounds = reader.ReadBool<"RelativeYToBounds">(false);

	if (oldX != m_X || oldY != m_Y || oldHidden != m_Hidden || oldRelativeYToBounds != m_RelativeYToBounds)
	{
		m_Skin->SetResizeWindowMode(RESIZEMODE_CHECK);	// Need to recalculate the window size
	}

	m_SolidBevel = (BEVELTYPE)reader.ReadInt<"BevelType">(BEVELTYPE_NONE);
	m_BevelColor = reader.ReadColor<"BevelColor">(Gfx::Color(Gfx::Color::White));
	m_BevelColor2 = reader.ReadColor<"BevelColor2">(Gfx::Color(Gfx::Color::Black));

	m_SolidColor = reader.ReadColor<"SolidColor">(Gfx::Color{});
	m_SolidColor2 = reader.ReadColor<"SolidColor2">(m_SolidColor);
	m_SolidAngle = (FLOAT)reader.ReadFloat<"GradientAngle">(0.0);

	m_Mouse.ReadOptions(parser, reader);

	UString toolTipText;
	reader.ReadString<"ToolTipText">(toolTipText, USTR(""));
	if (toolTipText.empty())
	{
		m_ToolTip.reset();
	}
	else
	{
		if (!m_ToolTip) m_ToolTip = std::make_unique<ToolTipData>();

		m_ToolTip->text = std::move(toolTipText);
		reader.ReadString<"ToolTipTitle">(m_ToolTip->title, USTR(""));
		reader.ReadString<"ToolTipIcon">(m_ToolTip->icon, USTR(""));
		m_ToolTip->width = reader.ReadInt<"ToolTipWidth">(1000);
		m_ToolTip->type = reader.ReadBool<"ToolTipType">(false);
		m_ToolTip->hidden = reader.ReadBool<"ToolTipHidden">(m_Skin->GetMeterToolTipHidden());
	}

	m_AntiAlias = reader.ReadBool<"AntiAlias">(false);

	m_Transformation = Gfx::Transform::Identity();
	const UString& transformation = reader.ReadString<"TransformationMatrix">(USTR(""));
	if (!transformation.empty())
	{
		StringParser values(transformation);
		FLOAT matrix[6] = { 0 };
		bool valid = true;
		for (auto& value : matrix)
		{
			if (values.IsConsumed())
			{
				valid = false;
				break;
			}

			value = (FLOAT)parser.ParseDouble(values.ConsumeUntilOrRest(USTR(';'), StringParser::SkipWhitespace), 0.0);
		}

		if (valid && values.IsConsumed())
		{
			m_Transformation = Gfx::Transform(matrix[0], matrix[1], matrix[2], matrix[3], matrix[4], matrix[5]);
		}
		else
		{
			LogErrorF(this, USTR("Meter: Incorrect number of values in TransformationMatrix=%s"), transformation.c_str());
		}
	}

	ReadContainerOptions(reader);
}

void Meter::ReadContainerOptions(ConfigParser::OptionReader& reader)
{
	const UString& container = reader.ReadString<"Container">(USTR(""));
	if (!container.empty() && StringUtil::EqualsIgnoreCase(m_Name, container))
	{
		LogErrorF(this, USTR("Container cannot self-reference: %s"), container.c_str());
		return;
	}

	if (!m_ContainerMeter || _wcsicmp(m_ContainerMeter->GetName(), container.c_str()) != 0)
	{
		if (m_ContainerMeter)
		{
			m_ContainerMeter->RemoveContainerItem(this);
			m_ContainerMeter = nullptr;
		}

		if (!container.empty())
		{
			auto meter = m_Skin->GetMeter(container);
			if (meter)
			{
				meter->AddContainerItem(this);
				m_ContainerMeter = meter;
			}
			else
			{
				LogErrorF(this, USTR("Invalid container: %s"), container.c_str());
			}
		}
	}

	// The first contained meter in a container is required to be relative to
	// the top/left of the container meter
	if (m_ContainerMeter)
	{
		const auto& items = m_ContainerMeter->GetContainerItems();
		if (items.size() > 0 && items[0] == this)
		{
			m_RelativeX = m_RelativeY = POSITION_RELATIVE_TL;
		}
	}
}

// Binds this meter to the given measure. The same measure can be bound to
// several meters but one meter and only be bound to one measure.
void Meter::BindMeasures(ConfigParser::OptionReader& reader)
{
	BindPrimaryMeasure(reader, false);
}

// Creates the given meter. This is the factory method for the meters.
// If new meters are implemented this method needs to be updated.
Meter* Meter::Create(const WCHAR* meter, Skin* skin, const WCHAR* name)
{
	if (_wcsicmp(USTR("STRING"), meter) == 0)
	{
		return new MeterString(skin, name);
	}
	else if (_wcsicmp(USTR("TEXTEDIT"), meter) == 0)
	{
		return new MeterTextEdit(skin, name);
	}
	else if (_wcsicmp(USTR("IMAGE"), meter) == 0)
	{
		return new MeterImage(skin, name);
	}
	else if (_wcsicmp(USTR("SVG"), meter) == 0)
	{
		return new MeterSvg(skin, name);
	}
	else if (_wcsicmp(USTR("HISTOGRAM"), meter) == 0)
	{
		return new MeterHistogram(skin, name);
	}
	else if (_wcsicmp(USTR("BAR"), meter) == 0)
	{
		return new MeterBar(skin, name);
	}
	else if (_wcsicmp(USTR("BITMAP"), meter) == 0)
	{
		return new MeterBitmap(skin, name);
	}
	else if (_wcsicmp(USTR("LINE"), meter) == 0)
	{
		return new MeterLine(skin, name);
	}
	else if (_wcsicmp(USTR("ROUNDLINE"), meter) == 0)
	{
		return new MeterRoundLine(skin, name);
	}
	else if (_wcsicmp(USTR("ROTATOR"), meter) == 0)
	{
		return new MeterRotator(skin, name);
	}
	else if (_wcsicmp(USTR("BUTTON"), meter) == 0)
	{
		return new MeterButton(skin, name);
	}
	else if (_wcsicmp(USTR("SHAPE"), meter) == 0)
	{
		return new MeterShape(skin, name);
	}

	LogErrorF(skin, USTR("Meter=%s is not valid in [%s]"), meter, name);

	return nullptr;
}

// Updates the value(s) from the measures. Derived classes should
// only update if this returns true;
bool Meter::Update()
{
	// Only update the meter's value when the divider is equal to the counter
	return UpdateCounter();
}

// Reads and binds the primary MeasureName. This must always be called in overridden
// BindMeasures() implementations.
bool Meter::BindPrimaryMeasure(ConfigParser::OptionReader& reader, bool optional)
{
	m_Measures.clear();

	const UString& measureName = reader.ReadString<"MeasureName">(USTR(""));

	Measure* measure = m_Skin->GetParser().GetMeasure(measureName);
	if (measure)
	{
		m_Measures.push_back(measure);
		return true;
	}
	else if (!optional)
	{
		LogErrorF(this, USTR("MeasureName=%s is not valid"), measureName.c_str());
	}

	return false;
}

// Reads and binds secondary measures (MeasureName2 - MeasureNameN).
void Meter::BindSecondaryMeasures(ConfigParser::OptionReader& reader)
{
	auto& parser = m_Skin->GetParser();
	if (!m_Measures.empty())
	{
		WCHAR tmpName[64];

		int i = 2;
		do
		{
			_snwprintf_s(tmpName, _TRUNCATE, USTR("MeasureName%i"), i);
			const UString& measureName = reader.ReadString(tmpName, USTR(""));
			Measure* measure = parser.GetMeasure(measureName);
			if (measure)
			{
				m_Measures.push_back(measure);
			}
			else
			{
				if (!measureName.empty())
				{
					LogErrorF(this, USTR("MeasureName%i=%s is not valid"), i, measureName.c_str());
				}

				break;
			}
			++i;
		}
		while (true);
	}
}

// Replaces %1, %2, ... with the corresponding measure value.
bool Meter::ReplaceMeasures(UString& str, AUTOSCALE autoScale, double scale, int decimals, bool percentual)
{
	bool replaced = false;

	if (str.find(USTR('%')) != UString::npos)
	{
		WCHAR buffer[64];

		for (size_t i = m_Measures.size(); i > 0; --i)
		{
			size_t len = _snwprintf_s(buffer, _TRUNCATE, USTR("%%%i"), (int)i);
			size_t start = 0, pos;

			const UStringView measureValue = m_Measures[i - 1]->GetStringOrFormattedValue(
				autoScale, scale, decimals, percentual);

			do
			{
				pos = str.find(buffer, start, len);
				if (pos != UString::npos)
				{
					str.replace(pos, len, measureValue);
					start = pos + measureValue.length();
					replaced = true;
				}
			}
			while (pos != UString::npos);
		}
	}

	return replaced;
}

void Meter::CreateToolTip()
{
	HWND hSkin = m_Skin->GetWindow();
	HINSTANCE hInstance = GetRainmeter().GetModuleInstance();
	DWORD style = WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP;

	if (m_ToolTip->type)
	{
		style |= TTS_BALLOON;
	}

	HWND hwndTT = CreateWindowEx(WS_EX_TOPMOST,
		TOOLTIPS_CLASS,
		nullptr,
		style,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		CW_USEDEFAULT,
		hSkin,
		nullptr,
		hInstance,
		nullptr);

	if (hwndTT)
	{
		WindowsTheme::ApplyToTooltip(hwndTT);
		SetWindowPos(hwndTT, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

		RECT rc = { 0 };
		GetMeterVisibleRect(rc);
		rc = m_Skin->LogicalToPhysical(rc);

		TOOLINFO ti = { sizeof(TOOLINFO), TTF_SUBCLASS, hSkin, 0, rc, hInstance };

		SendMessage(hwndTT, TTM_ADDTOOL, 0, (LPARAM)&ti);

		m_ToolTip->handle = hwndTT;
		UpdateToolTip();
	}
}

void Meter::UpdateToolTip()
{
	if (!m_ToolTip) return;

	HWND hwndTT = m_ToolTip->handle;
	if (!hwndTT)
	{
		CreateToolTip();  // Creates the window and calls back here once it exists.
		return;
	}

	TOOLINFO ti = {sizeof(TOOLINFO)};
	ti.hwnd = m_Skin->GetWindow();

	SendMessage(hwndTT, TTM_GETTOOLINFO, 0, (LPARAM)&ti);

	UString text = m_ToolTip->title;
	if (!text.empty())
	{
		HICON hIcon = nullptr;
		bool destroy = false;

		if (!m_ToolTip->icon.empty())
		{
			const WCHAR* tipIcon = m_ToolTip->icon.c_str();
			if (_wcsicmp(tipIcon, USTR("INFO")) == 0)
			{
				hIcon = (HICON)TTI_INFO;
			}
			else if (_wcsicmp(tipIcon, USTR("WARNING")) == 0)
			{
				hIcon = (HICON)TTI_WARNING;
			}
			else if (_wcsicmp(tipIcon, USTR("ERROR")) == 0)
			{
				hIcon = (HICON)TTI_ERROR;
			}
			else if (_wcsicmp(tipIcon, USTR("QUESTION")) == 0)
			{
				hIcon = LoadIcon(nullptr, IDI_QUESTION);
			}
			else if (_wcsicmp(tipIcon, USTR("SHIELD")) == 0)
			{
				hIcon = LoadIcon(nullptr, IDI_SHIELD);
			}
			else
			{
				UString iconPath = m_ToolTip->icon;
				m_Skin->MakePathAbsolute(iconPath);
				hIcon = (HICON)LoadImage(nullptr, iconPath.c_str(), IMAGE_ICON, 0, 0, LR_LOADFROMFILE);
				destroy = true;
			}
		}

		ReplaceMeasures(text);
		SendMessage(hwndTT, TTM_SETTITLE, (WPARAM)hIcon, (LPARAM)text.c_str());

		if (destroy)
		{
			DestroyIcon(hIcon);
		}
	}
	else
	{
		SendMessage(hwndTT, TTM_SETTITLE, (WPARAM)nullptr, (LPARAM)USTR(""));
	}

	text = m_ToolTip->text;
	ReplaceMeasures(text);
	ti.lpszText = (LPTSTR)text.c_str();

	const bool isVisible = GetMeterVisibleRect(ti.rect);
	ti.rect = m_Skin->LogicalToPhysical(ti.rect);

	SendMessage(hwndTT, TTM_SETTOOLINFO, 0, (LPARAM)&ti);
	SendMessage(hwndTT, TTM_SETMAXTIPWIDTH, 0, m_Skin->LogicalToPhysical((int)m_ToolTip->width));

	if (m_ToolTip->hidden || m_ToolTipDisabled || !isVisible)
	{
		SendMessage(hwndTT, TTM_ACTIVATE, FALSE, 0);
	}
	else
	{
		SendMessage(hwndTT, TTM_ACTIVATE, !IsHidden(), 0);
	}
}

bool Meter::Draw(Gfx::Canvas& canvas)
{
	if (IsHidden()) return false;

	canvas.SetAntiAliasing(m_AntiAlias);

	if (m_SolidColor.a != 0.0f || m_SolidColor2.a != 0.0f)
	{
		const FLOAT x = (FLOAT)GetX();
		const FLOAT y = (FLOAT)GetY();

		const Gfx::Rect r = Gfx::Rect(x, y, x + (FLOAT)m_W, y + (FLOAT)m_H);

		if (m_SolidColor.r == m_SolidColor2.r && m_SolidColor.g == m_SolidColor2.g &&
			m_SolidColor.b == m_SolidColor2.b && m_SolidColor.a == m_SolidColor2.a)
		{
			canvas.FillRectangle(r, m_SolidColor);
		}
		else
		{
			canvas.FillGradientRectangle(r, m_SolidColor, m_SolidColor2, (FLOAT)m_SolidAngle);
		}
	}

	if (m_SolidBevel != BEVELTYPE_NONE)
	{
		Gfx::Color lightColor = m_BevelColor;
		Gfx::Color darkColor = m_BevelColor2;

		if (m_SolidBevel == BEVELTYPE_DOWN)
		{
			std::swap(lightColor, darkColor);
		}

		// The bevel is drawn outside the meter
		const FLOAT x = (FLOAT)GetX();
		const FLOAT y = (FLOAT)GetY();
		const Gfx::Rect rect = Gfx::Rect(
			x - 2.0f,
			y - 2.0f,
			x + (FLOAT)m_W + 2.0f,
			y + (FLOAT)m_H + 2.0f);
		DrawBevel(canvas, rect, lightColor, darkColor, m_AntiAlias);
	}

	return true;
}

void Meter::DrawBevel(Gfx::Canvas& canvas, const Gfx::Rect& rect, const Gfx::Color& light, const Gfx::Color& dark, const bool offsetMode)
{
	// Simulate GDI+ "PixelOffsetModeHalf" offset mode
	const FLOAT offset = offsetMode ? 0.0f : 0.5f;

	const FLOAT w = 1.0f;
	const FLOAT l = rect.left + offset;
	const FLOAT t = rect.top + offset;
	const FLOAT r = rect.right;
	const FLOAT b = rect.bottom;

	canvas.DrawLine(light, l,     t,     l,     b,     w);
	canvas.DrawLine(light, l,     t,     r,     t,     w);
	canvas.DrawLine(light, l + w, t,     l + w, b - w, w);
	canvas.DrawLine(light, l,     t + w, r - w, t + w, w);

	canvas.DrawLine(dark,  l,     b,     r,     b,     w);
	canvas.DrawLine(dark,  r,     t,     r,     b,     w);
	canvas.DrawLine(dark,  l + w, b - w, r - w, b - w, w);
	canvas.DrawLine(dark,  r - w, t + w, r - w, b - w, w);
}
