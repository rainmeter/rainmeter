// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "../Common/IniFile.h"
#include "../Common/MathParser.h"
#include "../Common/ParseUtil.h"
#include "../Common/PathUtil.h"
#include "../Common/ScopedFunction.h"
#include "../Common/StringParser.h"
#include "../Common/StringUtil.h"
#include "../Common/TimeUtil.h"
#include "ConfigParser.h"
#include "Util.h"
#include "Rainmeter.h"
#include "Skin.h"
#include "System.h"
#include "MonitorUtil.h"
#include "Measure.h"
#include "MeasurePlugin.h"
#include "MeasureScript.h"
#include "MeasureTime.h"
#include "Meter.h"
#include "MeterTextEdit.h"
#include "resource.h"

namespace {

enum class VariableType : BYTE
{
	Ampersand,
	Hash,
	Percent,
	Dollar,
	Backslash
};

std::optional<VariableType> VariableTypeForKey(WCHAR key)
{
	if (key == USTR('&')) return VariableType::Ampersand;
	if (key == USTR('#')) return VariableType::Hash;
	if (key == USTR('%')) return VariableType::Percent;
	if (key == USTR('$')) return VariableType::Dollar;
	if (key == USTR('\\')) return VariableType::Backslash;
	return std::nullopt;
}

void LogFormulaError(const WCHAR* error, const WCHAR* formula)
{
	LogErrorF(USTR("Formula: %s: %s"), error, formula);
}

void LogFormulaKeyError(Skin* skin, const WCHAR* error, UStringView section, UStringView key)
{
	LogErrorF(skin, USTR("Formula: %s in key \"%.*s\" in [%.*s]"), error, (int)key.length(), key.data(), (int)section.length(), section.data());
}

std::optional<UString> GetRectComponent(StringParser& strParser, const RECT& rect)
{
	if (strParser.ConsumeRest(USTR("X"))) return fmt::to_wstring(rect.left);
	if (strParser.ConsumeRest(USTR("Y"))) return fmt::to_wstring(rect.top);
	if (strParser.ConsumeRest(USTR("W"))) return fmt::to_wstring(rect.right - rect.left);
	if (strParser.ConsumeRest(USTR("H"))) return fmt::to_wstring(rect.bottom - rect.top);

	return std::nullopt;
}

}  // namespace

ConfigParser::ConfigParser() :
	m_Skin()
{
}

ConfigParser::~ConfigParser()
{
}

ConfigParser::OptionReader::OptionReader(ConfigParser& parser, Section* section, UStringView sectionName, IniSectionID sectionID, ReadOptionInheritMode inheritMode) :
	m_Parser(parser),
	m_Section(section),
	m_SectionName(sectionName),
	m_SectionID(sectionID)
{
	if (inheritMode != ReadOptionInheritMode::None)
	{
		UStringView inherit = parser.ReadString(*this, IniNameRegistry::InternOption<"@Inherit">());
		if (inherit.empty() && inheritMode == ReadOptionInheritMode::InheritAndMeterStyle)
		{
			inherit = parser.ReadString(*this, IniNameRegistry::InternOption<"MeterStyle">());
		}

		StringParser::ForEachToken(inherit, USTR('|'), [&](UStringView name)
		{
			const auto id = IniNameRegistry::FindSection(name);
			if (id) m_InheritChain.push_back(*id);
		});
	}
}

ConfigParser::OptionReader ConfigParser::GetOptionReader(UStringView sectionName, IniSectionID sectionID)
{
	return OptionReader(*this, nullptr, sectionName, sectionID, ReadOptionInheritMode::None);
}

ConfigParser::OptionReader ConfigParser::GetOptionReader(Section* section)
{
	return OptionReader(*this, section, section->GetOriginalName(), section->GetSectionID(), ReadOptionInheritMode::None);
}

ConfigParser::OptionReader ConfigParser::GetInheritableOptionReader(UStringView sectionName, IniSectionID sectionID, bool allowMeterStyle)
{
	const auto inheritMode = allowMeterStyle ? ReadOptionInheritMode::InheritAndMeterStyle : ReadOptionInheritMode::InheritOnly;
	return OptionReader(*this, nullptr, sectionName, sectionID, inheritMode);
}

ConfigParser::OptionReader ConfigParser::GetInheritableOptionReader(UStringView sectionName, IniSectionID sectionID, bool allowMeterStyle, Section* section)
{
	const auto inheritMode = allowMeterStyle ? ReadOptionInheritMode::InheritAndMeterStyle : ReadOptionInheritMode::InheritOnly;
	return OptionReader(*this, section, sectionName, sectionID, inheritMode);
}

ConfigParser::OptionReader ConfigParser::GetInheritableOptionReader(Section* section, bool allowMeterStyle)
{
	const auto inheritMode = allowMeterStyle ? ReadOptionInheritMode::InheritAndMeterStyle : ReadOptionInheritMode::InheritOnly;
	return OptionReader(*this, section, section->GetOriginalName(), section->GetSectionID(), inheritMode);
}

void ConfigParser::Initialize(const UString& filename, Skin* skin, LPCTSTR skinSection)
{
	m_Skin = skin;
	m_SyntaxVersion = 1;

	m_Sections.clear();
	m_IniFiles.clear();
	m_SectionNames.clear();
	m_Values.clear();
	m_Variables.clear();
	m_OriginalVariableNames.clear();

	m_CurrentPath = PathUtil::GetFolderFromFilePath(filename);
	m_SectionNamesInsertPos = m_SectionNames.end();

	if (!filename.empty()) ReadIniFile(filename, skinSection);

	ReadVariables();

	// Clear and minimize
	m_FoundSections.clear();
	m_ListVariables.clear();
	m_SectionNamesInsertPos = m_SectionNames.end();
}

void ConfigParser::ReadVariables()
{
	auto reader = GetOptionReader(USTR("Variables"), IniNameRegistry::InternSection<"Variables">());
	std::list<UString>::const_iterator iter = m_ListVariables.begin();
	for ( ; iter != m_ListVariables.end(); ++iter)
	{
		SetVariable((*iter), reader.ReadString(FindOptionID(*iter), USTR(""), { .sectionVariables = false }));
	}
}

void ConfigParser::SetVariable(UStringView strVariable, UStringView strValue)
{
	const auto& [iter, inserted] = m_Variables.insert_or_assign(StrToUpper(strVariable), UString(strValue));
	if (inserted)
	{
		m_OriginalVariableNames[iter->first] = strVariable;
	}
}

bool ConfigParser::GetVariable(UStringView strVariable, UString& strValue, bool isNewStyle)
{
	Section* section = m_Skin ? m_Skin->GetCurrentSection() : nullptr;
	return GetVariable(strVariable, strValue, section, MonitorVariableMode::DEFAULT_LOGICAL, isNewStyle);
}

bool ConfigParser::GetVariable(UStringView strVariable, UString& strValue, Section* currentSection, MonitorVariableMode monitorVariableMode, bool isNewStyle)
{
	// #1: Built-in variables
	auto result = GetBuiltInVariable(strVariable, currentSection);

	// #2: Current config variables
	if (!result) result = GetCurrentConfigVariable(strVariable);

	// #3: Monitor variables
	if (!result) result = GetMonitorVariable(strVariable, monitorVariableMode);

	if (result)
	{
		strValue.swap(*result);
		return true;
	}

	// #4: User-defined variables
	auto iter = m_Variables.find(StrToUpper(strVariable));
	if (iter != m_Variables.end())
	{
		strValue = (*iter).second;
		return true;
	}

	return false;
}

std::optional<UString> ConfigParser::GetDollarVariable(UStringView variableStr)
{
	if (auto result = GetDollarSkinVariable(variableStr))
	{
		return result;
	}

	return GetDollarDisplayVariable(variableStr);
}

std::optional<UString> ConfigParser::GetBuiltInVariable(UStringView variableStr, Section* currentSection)
{
	auto strParser = StringParser(variableStr);

	if (strParser.ConsumeRest(USTR('@')) && m_Skin) return m_Skin->GetResourcesPath();

	if (strParser.ConsumeSuffix(USTR("Path")))
	{
		if (strParser.ConsumeRest(USTR("Program"))) return GetRainmeter().GetPath();
		if (strParser.ConsumeRest(USTR("Settings"))) return GetRainmeter().GetSettingsPath();
		if (strParser.ConsumeRest(USTR("Skins"))) return GetRainmeter().GetSkinPath();
		if (strParser.ConsumeRest(USTR("Plugins"))) return GetRainmeter().GetPluginPath();
		if (strParser.ConsumeRest(USTR("Current"))) return m_CurrentPath;
		if (strParser.ConsumeRest(USTR("Addons"))) return GetRainmeter().GetAddonPath();
		if (strParser.ConsumeRest(USTR("RootConfig")) && m_Skin) return m_Skin->GetRootPath();
		return std::nullopt;
	}

	if (strParser.Consume(USTR("Current")))
	{
		if (strParser.ConsumeRest(USTR("Section"))) return currentSection ? currentSection->GetOriginalName() : USTR("");
		if (strParser.ConsumeRest(USTR("File")) && m_Skin) return m_Skin->GetFileName();
		if (strParser.ConsumeRest(USTR("Config")) && m_Skin) return m_Skin->GetFolderPath();
		return std::nullopt;
	}

	if (strParser.ConsumeRest(USTR("ConfigEditor"))) return GetRainmeter().GetSkinEditor();
	if (strParser.ConsumeRest(USTR("CRLF"))) return USTR("\n");
	if (strParser.ConsumeRest(USTR("ProgramDrive"))) return GetRainmeter().GetDrive();
	if (strParser.ConsumeRest(USTR("RootConfig")) && m_Skin) return m_Skin->GetRootName();

	return std::nullopt;
}

const UString* ConfigParser::GetVariableOriginalName(const UString& strVariable)
{
	const UString strTmp = StrToUpper(strVariable);

	// User-defined variables
	auto iter = m_OriginalVariableNames.find(strTmp);
	if (iter != m_OriginalVariableNames.end())
	{
		return &(*iter).second;
	}

	return nullptr;
}

std::optional<UString> ConfigParser::GetSectionVariable(UStringView variableStr, Section* currentSection, void* logEntry)
{
	if (!m_Skin) return std::nullopt;

	StringParser strParser(variableStr);
	UStringView section = strParser.ConsumeUntilLast(USTR(':'), USTR('('));
	if (section.empty()) return std::nullopt;

	const UStringView selector = strParser.Remaining();
	const bool isKeySelector = !selector.empty() && iswalpha(selector.front());

	if (isKeySelector)
	{
		// [Meter:X], [Meter:Y], [Meter:W], [Meter:H]
		Meter* meter = m_Skin->GetMeter(section);
		if (meter)
		{
			if (strParser.ConsumeRest(USTR("X"))) return fmt::to_wstring(meter->GetX());
			if (strParser.ConsumeRest(USTR("Y"))) return fmt::to_wstring(meter->GetY());
			if (strParser.ConsumeRest(USTR("W"))) return fmt::to_wstring(meter->GetW());
			if (strParser.ConsumeRest(USTR("H"))) return fmt::to_wstring(meter->GetH());
			if (strParser.ConsumeRest(USTR("XW"))) return fmt::to_wstring(meter->GetX() + meter->GetW());
			if (strParser.ConsumeRest(USTR("YH"))) return fmt::to_wstring(meter->GetY() + meter->GetH());
			return std::nullopt;
		}
	}

	// Number: [Measure:], [Measure:dec]
	// Percentual: [Measure:%], [Measure:%, dec]
	// Scale: [Measure:/scale], [Measure:/scale, dec]
	// Max/Min: [Measure:MaxValue], [Measure:MaxValue:/scale, dec] ('%' cannot be used)
	// EscapeRegExp: [Measure:EscapeRegExp] (Escapes regular expression syntax, used for 'IfMatch')
	// EncodeUrl: [Measure:EncodeUrl] (Escapes URL reserved characters)
	// TimeStamp: [TimeMeasure:TimeStamp] (ONLY for Time measures, returns the Windows timestamp of the measure)

	// Script: [ScriptMeasure:SomeFunction()], [ScriptMeasure:Something('Something')]
	// NOTE: Parenthesis are required. Arguments enclosed in single or double quotes are treated as strings, otherwise
	//   they are treated as numbers. If the lua function returns a number, it will be converted to a string.
	enum class ValueType
	{
		Raw,
		Percentual,
		Max,
		Min,
		EscapeRegExp,
		EncodeUrl,
		TimeStamp,
	} valueType = ValueType::Raw;

	if (isKeySelector)
	{
		if (strParser.ConsumeRest(USTR("MaxValue")))
		{
			valueType = ValueType::Max;
		}
		else if (strParser.ConsumeRest(USTR("MinValue")))
		{
			valueType = ValueType::Min;
		}
		else if (strParser.ConsumeRest(USTR("EscapeRegExp")))
		{
			valueType = ValueType::EscapeRegExp;
		}
		else if (strParser.ConsumeRest(USTR("EncodeUrl")))
		{
			valueType = ValueType::EncodeUrl;
		}
		else if (strParser.ConsumeRest(USTR("TimeStamp")))
		{
			valueType = ValueType::TimeStamp;
		}
		else
		{
			// Check if calling a Script/Plugin measure
			Measure* measure = m_Skin->GetMeasure(section);
			if (!measure) return std::nullopt;

			UString value;
			const auto type = measure->GetTypeID();
			std::optional<CurrentSectionScope> sectionScope;

			if (currentSection && (type == TypeID<MeasureScript>() || type == TypeID<MeasurePlugin>()))
			{
				sectionScope.emplace(m_Skin, currentSection);
			}

			if (type == TypeID<MeasureScript>())
			{
				MeasureScript* script = (MeasureScript*)measure;
				if (script->CommandWithReturn(selector, value, logEntry)) return value;
			}
			else if (type == TypeID<MeasurePlugin>())
			{
				MeasurePlugin* plugin = (MeasurePlugin*)measure;
				if (plugin->CommandWithReturn(selector, value, logEntry)) return value;
			}

			return std::nullopt;
		}
	}
	else
	{
		const size_t keyColonPos = section.find_last_of(USTR(':'));
		if (keyColonPos != UStringView::npos)
		{
			const UStringView keySelector = section.substr(keyColonPos + 1);
			if (StringUtil::EqualsIgnoreCase(keySelector, USTR("MaxValue")))
			{
				valueType = ValueType::Max;
				section = section.substr(0, keyColonPos);
			}
			else if (StringUtil::EqualsIgnoreCase(keySelector, USTR("MinValue")))
			{
				valueType = ValueType::Min;
				section = section.substr(0, keyColonPos);
			}
		}
	}

	Measure* measure = m_Skin->GetMeasure(section);
	if (measure)
	{
		if (valueType == ValueType::EscapeRegExp)
		{
			UString value(measure->GetStringValue().value_or(USTR("")));
			StringUtil::EscapeRegExp(value);
			return value;
		}
		else if (valueType == ValueType::EncodeUrl)
		{
			UString value(measure->GetStringValue().value_or(USTR("")));
			StringUtil::EncodeUrl(value);
			return value;
		}
		else if (measure->GetTypeID() == TypeID<MeasureTime>() && valueType == ValueType::TimeStamp)
		{
			MeasureTime* time = (MeasureTime*)measure;
			return ToUString(time->GetTimeStamp().QuadPart / TimeUtil::TicksPerSecond);
		}

		int scale = 1;
		const bool hasDecimals = strParser.Remaining().find(USTR(',')) != UStringView::npos;
		bool parseDecimals = false;
		if (strParser.Consume(USTR('%')))  // Percentual
		{
			if (valueType == ValueType::Max || valueType == ValueType::Min)
			{
				// '%' cannot be used with Max/Min values.
				return std::nullopt;
			}

			valueType = ValueType::Percentual;
		}
		else if (strParser.Consume(USTR('/')))  // Scale
		{
			scale = strParser.ConsumeInt(StringParser::SkipWhitespace).value_or(0);
			if (scale == 0)
			{
				// Invalid scale value.
				return std::nullopt;
			}
		}
		else
		{
			if (hasDecimals) return std::nullopt;
			parseDecimals = true;
		}

		const double value =
			(valueType == ValueType::Percentual) ? measure->GetRelativeValue() * 100.0 :
			(valueType == ValueType::Max)        ? measure->GetMaxValue() / scale :
			(valueType == ValueType::Min)        ? measure->GetMinValue() / scale :
			                                       measure->GetValue() / scale;
		int decimals = 10;
		bool decimalsSpecified = false;
		if (hasDecimals)
		{
			strParser.ConsumeUntil(USTR(','));
			strParser.ConsumeWhitespace();
			decimalsSpecified = !strParser.IsConsumed();
			if (decimalsSpecified) decimals = strParser.ConsumeInt().value_or(0);
		}
		else if (parseDecimals)
		{
			strParser.ConsumeWhitespace();
			decimalsSpecified = !strParser.IsConsumed();
			if (decimalsSpecified) decimals = strParser.ConsumeInt().value_or(0);
		}
		decimals = std::clamp(decimals, 0, 32);

		WCHAR format[32] = { 0 };
		WCHAR buffer[128] = { 0 };
		_snwprintf_s(format, _TRUNCATE, USTR("%%.%if"), decimals);
		int bufferLen = _snwprintf_s(buffer, _TRUNCATE, format, value);

		if (!decimalsSpecified)
		{
			// Remove trailing zeros if decimal count was not specified.
			measure->RemoveTrailingZero(buffer, bufferLen);
			bufferLen = (int)wcslen(buffer);
		}

		return UString(buffer, bufferLen);
	}

	return std::nullopt;
}

std::optional<UString> ConfigParser::GetCurrentConfigVariable(UStringView variableStr)
{
	if (!m_Skin) return std::nullopt;

	auto strParser = StringParser(variableStr);
	if (!strParser.Consume(USTR("CURRENTCONFIG"))) return std::nullopt;
	if (strParser.ConsumeRest(USTR("X"))) return fmt::to_wstring(m_Skin->GetPositionAsVirtualized().x);
	if (strParser.ConsumeRest(USTR("Y"))) return fmt::to_wstring(m_Skin->GetPositionAsVirtualized().y);
	if (strParser.ConsumeRest(USTR("WIDTH"))) return fmt::to_wstring(m_Skin->GetCurrentConfigW());
	if (strParser.ConsumeRest(USTR("HEIGHT"))) return fmt::to_wstring(m_Skin->GetCurrentConfigH());
	if (strParser.ConsumeRest(USTR("ZPOS"))) return fmt::to_wstring((int)m_Skin->GetWindowZPosition());

	return std::nullopt;
}

// Examples: [$SkinX], [$SkinDpiScale]
std::optional<UString> ConfigParser::GetDollarSkinVariable(UStringView variableStr)
{
	if (!m_Skin) return std::nullopt;

	auto strParser = StringParser(variableStr);
	if (!strParser.Consume(USTR("Skin"))) return std::nullopt;

	if (strParser.ConsumeRest(USTR("X"))) return fmt::to_wstring(m_Skin->GetPositionAsVirtualized().x);
	if (strParser.ConsumeRest(USTR("Y"))) return fmt::to_wstring(m_Skin->GetPositionAsVirtualized().y);
	if (strParser.ConsumeRest(USTR("W"))) return fmt::to_wstring(m_Skin->GetCurrentConfigW());
	if (strParser.ConsumeRest(USTR("H"))) return fmt::to_wstring(m_Skin->GetCurrentConfigH());

	if (strParser.Consume(USTR("Physical")))
	{
		if (strParser.ConsumeRest(USTR("X"))) return fmt::to_wstring(m_Skin->GetPositionAsPhysical().x);
		if (strParser.ConsumeRest(USTR("Y"))) return fmt::to_wstring(m_Skin->GetPositionAsPhysical().y);
		if (strParser.ConsumeRest(USTR("W"))) return fmt::to_wstring(m_Skin->GetPhysicalWindowW());
		if (strParser.ConsumeRest(USTR("H"))) return fmt::to_wstring(m_Skin->GetPhysicalWindowH());
		return std::nullopt;
	}

	if (strParser.Consume(USTR("Zoomed")))
	{
		if (strParser.ConsumeRest(USTR("W"))) return fmt::to_wstring(m_Skin->GetZoomedWindowW());
		if (strParser.ConsumeRest(USTR("H"))) return fmt::to_wstring(m_Skin->GetZoomedWindowH());
		return std::nullopt;
	}

	if (strParser.ConsumeRest(USTR("ZPos"))) return fmt::to_wstring((int)m_Skin->GetWindowZPosition());
	if (strParser.ConsumeRest(USTR("DpiFactor"))) return fmt::format(USTR("{0:.5g}"), m_Skin->GetDpiScale());
	if (strParser.ConsumeRest(USTR("ZoomFactor"))) return fmt::format(USTR("{0:.5g}"), m_Skin->GetZoomScale());
	if (strParser.ConsumeRest(USTR("Visible"))) return m_Skin->IsWindowUnoccluded() ? USTR("1") : USTR("0");

	return std::nullopt;
}

// Examples: [$DisplayDisplayName], [$DisplayX], [$DisplayWorkAreaPhysicalH], [$DisplayDevice1DpiFactor], [$DisplayVirtualScreenW]
std::optional<UString> ConfigParser::GetDollarDisplayVariable(UStringView variableStr)
{
	const auto& monitorsInfo = MonitorUtil::GetMultiMonitorInfo();
	const auto& monitors = monitorsInfo.monitors;
	if (monitors.empty()) return std::nullopt;

	auto strParser = StringParser(variableStr);
	if (!strParser.Consume(USTR("Display"))) return std::nullopt;
	auto index = strParser.ConsumeInt();

	const bool device = !index && strParser.Consume(USTR("Device"));
	if (device) index = strParser.ConsumeInt();

	if (!index && strParser.ConsumeRest(USTR("Count")))
	{
		return fmt::to_wstring(device ? monitorsInfo.GetDeviceCount() : monitorsInfo.GetDisplayCount());
	}

	// The virtual screen spans every display, so it takes no index and has no work area.
	if (!index && !device && strParser.Consume(USTR("VirtualScreen")))
	{
		const bool physical = strParser.Consume(USTR("Physical"));
		return GetRectComponent(strParser, physical ? monitorsInfo.virtualScreen : monitorsInfo.logicalVirtualScreen);
	}

	static MonitorInfo s_EmptyMonitor = {};
	const auto* monitor =
		index ? (device ? monitorsInfo.GetByDeviceNumber(*index) : monitorsInfo.GetByDisplayNumber(*index)) :
		m_Skin ? monitorsInfo.GetForWindow(m_Skin->GetWindow()) : monitorsInfo.GetByDeviceNumber(monitorsInfo.primary);
	if (!monitor) monitor = &s_EmptyMonitor;

	if (strParser.ConsumeRest(USTR("Name"))) return device ? monitor->deviceName : monitor->monitorName;
	if (strParser.ConsumeRest(USTR("Number"))) return fmt::to_wstring(device ? monitor->deviceNumber : monitor->displayNumber);
	if (strParser.ConsumeRest(USTR("DpiFactor"))) return fmt::format(USTR("{0:.5g}"), (double)monitor->dpi / USER_DEFAULT_SCREEN_DPI);

	const bool work = strParser.Consume(USTR("WorkArea"));
	const bool physical = strParser.Consume(USTR("Physical"));
	const auto& rect =
		work ?
		(physical ? monitor->work : monitor->logicalWork) :
		(physical ? monitor->screen : monitor->logicalScreen);

	return GetRectComponent(strParser, rect);
}

std::optional<UString> ConfigParser::GetMonitorVariable(UStringView variableStr, MonitorVariableMode monitorVariableMode)
{
	enum class MonitorArea
	{
		Screen,
		Work,
		VirtualScreen
	};

	enum class MonitorComponent
	{
		X,
		Y,
		Width,
		Height
	};

	auto strParser = StringParser(variableStr);
	bool physical = false;
	bool primary = false;
	int monitorNumber = -1;
	MonitorArea area = MonitorArea::Screen;
	MonitorComponent component = MonitorComponent::X;

	if (strParser.Consume(USTR('P')))
	{
		if (strParser.Consume(USTR("WORKAREA")))
		{
			primary = true;
			area = MonitorArea::Work;
		}
		else if (strParser.Consume(USTR("SCREENAREA")))
		{
			primary = true;
			area = MonitorArea::Screen;
		}
		else
		{
			return std::nullopt;
		}
	}
	else if (strParser.Consume(USTR("VSCREENAREA")))
	{
		area = MonitorArea::VirtualScreen;
	}
	else if (strParser.Consume(USTR("WORKAREA")))
	{
		area = MonitorArea::Work;
	}
	else if (strParser.Consume(USTR("SCREENAREA")))
	{
		area = MonitorArea::Screen;
	}
	else
	{
		return std::nullopt;
	}

	if (strParser.Consume(USTR("X")))
	{
		component = MonitorComponent::X;
	}
	else if (strParser.Consume(USTR("Y")))
	{
		component = MonitorComponent::Y;
	}
	else if (strParser.Consume(USTR("WIDTH")))
	{
		component = MonitorComponent::Width;
	}
	else if (strParser.Consume(USTR("HEIGHT")))
	{
		component = MonitorComponent::Height;
	}
	else
	{
		return std::nullopt;
	}

	if (strParser.Consume(USTR('@')))
	{
		if (primary || area == MonitorArea::VirtualScreen) return std::nullopt;

		const auto parsedMonitorNumber = strParser.ConsumeInt();
		if (!parsedMonitorNumber || *parsedMonitorNumber <= 0) return std::nullopt;

		monitorNumber = *parsedMonitorNumber;
	}

	if (!strParser.IsConsumed()) return std::nullopt;

	if (monitorVariableMode == MonitorVariableMode::FORCE_PHYSICAL)
	{
		physical = true;
	}

	const auto& monitorsInfo = MonitorUtil::GetMultiMonitorInfo();
	const auto& monitors = monitorsInfo.monitors;
	if (monitors.empty())
	{
		return std::nullopt;
	}

	RECT rect = {};
	if (area == MonitorArea::VirtualScreen)
	{
		rect = physical ? monitorsInfo.virtualScreen : monitorsInfo.logicalVirtualScreen;
	}
	else
	{
		int screenIndex = monitorsInfo.primary;
		if (monitorNumber > 0)
		{
			screenIndex = monitorNumber;
		}
		else if (!primary && m_Skin)
		{
			const bool horizontal = component == MonitorComponent::X || component == MonitorComponent::Width;
			if (horizontal && m_Skin->GetPosition().GetX().GetMonitor())
			{
				const int i = *m_Skin->GetPosition().GetX().GetMonitor();
				if (i >= 0 && (i == 0 || i <= (int)monitors.size() && monitors[i - 1].active))
				{
					screenIndex = i;
				}
			}
			else if (!horizontal && m_Skin->GetPosition().GetY().GetMonitor())
			{
				const int i = *m_Skin->GetPosition().GetY().GetMonitor();
				if (i >= 0 && (i == 0 || i <= (int)monitors.size() && monitors[i - 1].active))
				{
					screenIndex = i;
				}
			}
		}

		if (screenIndex == 0)
		{
			rect = physical ? monitorsInfo.virtualScreen : monitorsInfo.logicalVirtualScreen;
		}
		else
		{
			int monitorIndex = screenIndex - 1;
			const int primaryIndex = monitorsInfo.primary - 1;
			if (monitorIndex < 0 || monitorIndex >= (int)monitors.size())
			{
				return std::nullopt;
			}

			if (!monitors[monitorIndex].active)
			{
				if (primaryIndex < 0 || primaryIndex >= (int)monitors.size())
				{
					return std::nullopt;
				}

				monitorIndex = primaryIndex;
			}

			const auto& monitor = monitors[monitorIndex];
			rect =
				physical ?
				((area == MonitorArea::Work) ? monitor.work : monitor.screen) :
				((area == MonitorArea::Work) ? monitor.logicalWork : monitor.logicalScreen);
		}
	}

	switch (component)
	{
	case MonitorComponent::X: return fmt::to_wstring(rect.left);
	case MonitorComponent::Y: return fmt::to_wstring(rect.top);
	case MonitorComponent::Width: return fmt::to_wstring(rect.right - rect.left);
	case MonitorComponent::Height: return fmt::to_wstring(rect.bottom - rect.top);
	}

	return std::nullopt;
}

const WCHAR* ConfigParser::GetVariableSpecialChars(bool withBracket) const
{
	const WCHAR* specialChars = m_SyntaxVersion < 2 ? USTR("[%#") : USTR("[#");
	if (!withBracket) ++specialChars;
	return specialChars;
}

bool ConfigParser::ReplaceVariables(UString& result, bool isNewStyle)
{
	return ReplaceVariables(result, {}, MonitorVariableMode::DEFAULT_LOGICAL, isNewStyle);
}

bool ConfigParser::ReplaceVariables(UString& result, Section* currentSection, MonitorVariableMode monitorVariableMode, bool isNewStyle, std::optional<size_t> firstSpecialPos)
{
	bool replaced = false;
	const WCHAR* specialChars = GetVariableSpecialChars(true);
	const size_t specialPos = firstSpecialPos ? *firstSpecialPos : result.find_first_of(specialChars);
	if (specialPos == UString::npos) return false;

	if (m_SyntaxVersion < 2) PathUtil::ExpandEnvironmentVariables(result, specialPos);

	// Check for new-style variables ([#VAR])
	// Note: Most new-style variables are parsed later (when section variables are parsed),
	//   however, there are a few places where we just want to parse only variables (without
	//   section variables).
	if (isNewStyle)
	{
		replaced = ExpandSectionVariables(result, currentSection, monitorVariableMode, VariableExpandMode::HashOnly, nullptr, 0, specialPos);
	}

	// Check for old-style variables (#VAR#)
	constexpr UStringView currentSectionVariable = USTR("[#CURRENTSECTION]");
	size_t start = specialPos;
	size_t end = 0;
	while ((start = result.find(USTR('#'), start)) != UString::npos)
	{
		// This is a backward-compatibility hack for actions, which need [#CURRENTSECTION] even when
		// section-variable replacement is disabled. The token has only one '#', so handle it before
		// looking for the closing '#' of an old-style #VAR# variable. The match is intentionally
		// case-sensitive to preserve the old special-case behavior. New-style parsing already handles
		// this token; expanding an escaped one here would resolve it in [Variables] too early.
		if (!isNewStyle && currentSection && start != 0)
		{
			const size_t variableStart = start - 1;
			if (UStringView(result).substr(variableStart).starts_with(currentSectionVariable))
			{
				const auto& sectionName = currentSection->GetOriginalName();
				result.replace(variableStart, currentSectionVariable.length(), sectionName);
				start = variableStart + sectionName.length();
				replaced = true;
				continue;
			}
		}

		size_t si = start + 1;
		end = result.find(USTR('#'), si);
		if (end == UString::npos) break;

		size_t ei = end - 1;
		if (si != ei && result[si] == USTR('*') && result[ei] == USTR('*'))
		{
			result.erase(ei, 1);
			result.erase(si, 1);
			start = ei;
		}
		else
		{
			UString value;
			if (GetVariable(UStringView(&result[si], end - si), value, currentSection, monitorVariableMode))
			{
				result.replace(start, end - start + 1, value);
				start += value.length();
				replaced = true;
			}
			else
			{
				start = end;
			}
		}
	}

	return replaced;
}

bool ConfigParser::ReplaceMeasures(UString& result)
{
	return ReplaceMeasures(result, {}, MonitorVariableMode::DEFAULT_LOGICAL);
}

bool ConfigParser::ReplaceMeasures(UString& result, Section* currentSection, MonitorVariableMode monitorVariableMode)
{
	size_t start = result.find(USTR('['));
	if (start == UString::npos) return false;

	// Check for new-style measures (and section variables) [&Measure], [&Meter]
	// Note: This also parses regular variables as well (in case of nested variable types) eg. [#Var[&Measure]]
	bool replaced = ExpandSectionVariables(result, currentSection, monitorVariableMode, VariableExpandMode::AllKeys, nullptr, 0, start);

	// Check for old-style measures and section variables. [Measure], [Meter:X], etc.
	while ((start = result.find(USTR('['), start)) != UString::npos)
	{
		size_t si = start + 1;
		size_t end = result.find(USTR(']'), si);
		if (end == UString::npos)
		{
			break;
		}

		size_t next = result.find(USTR('['), si);
		if (next == UString::npos || end < next)
		{
			size_t ei = end - 1;
			if (si != ei && result[si] == USTR('*') && result[ei] == USTR('*'))
			{
				result.erase(ei, 1);
				result.erase(si, 1);
				start = ei;
			}
			else
			{
				const UStringView section = UStringView(result).substr(si, end - si);
				Measure* measure = GetMeasure(section);
				if (measure)
				{
					const UStringView value = measure->GetStringOrFormattedValue(AUTOSCALE_OFF, 1.0, -1, false);

					// Measure found, replace it with the value
					result.replace(start, end - start + 1, value);
					start += value.length();
					replaced = true;
				}
				else
				{
					if (auto value = GetSectionVariable(section, currentSection))
					{
						result.replace(start, end - start + 1, *value);
						start += value->length();
						replaced = true;
					}
					else
					{
						start = end;
					}
				}
			}
		}
		else
		{
			start = next;
		}
	}

	return replaced;
}

bool ConfigParser::ExpandSectionVariables(UString& str, const VariableExpandMode expandMode, Meter* meter, int depth, size_t start)
{
	return ExpandSectionVariables(str, {}, MonitorVariableMode::DEFAULT_LOGICAL, expandMode, meter, depth, start);
}

bool ConfigParser::ExpandSectionVariables(UString& str, Section* currentSection, MonitorVariableMode monitorVariableMode, const VariableExpandMode expandMode, Meter* meter, int depth, size_t start)
{
	constexpr int maxRecursionDepth = 10;
	if (depth > maxRecursionDepth) return false;

	// Since actions are parsed when executed, get the current active
	// section in case the current section variable is used.
	if (depth == 0 && m_Skin && (!currentSection || meter))
	{
		currentSection = meter ? meter : m_Skin->GetCurrentSection();
	}

	bool replaced = false;

	Logger::Entry delayedLogEntry = { Logger::Level::Debug, USTR(""), USTR(""), USTR("") };

	// Find the innermost section variable(s) first, then move outward (working left to right)
	size_t end = start;
	while ((end = str.find(USTR(']'), end)) != UString::npos)
	{
		bool found = false;

		const size_t ei = end - 1;
		size_t start = end;
		while (start != 0 && (start = str.rfind(USTR('['), start - 1)) != UString::npos)
		{
			found = false;
			size_t si = start + 2;  // Start index where escaped variable "should" be: [ *   *]

			// Check for escaped variables first, if found, skip to the next variable
			if (si != ei && str[si] == USTR('*') && str[ei] == USTR('*'))
			{
				// Normally we remove the *'s for escaped variable names here, however mouse actions
				// are parsed before being sent to the command handler where the rest of the
				// variables are parsed. So we need to leave the escape *'s when called from that
				// parser.
				if (expandMode != VariableExpandMode::DollarMouseOnly)
				{
					str.erase(ei, 1);
					str.erase(si, 1);
				}
				break;
			}

			--si;  // Move index to the "key" character (if it exists)

			// Avoid empty commands
			if (end == si) break;

			const WCHAR key = str[si];
			auto variable = UStringView(str).substr(si + 1, end - si - 1);
			if (variable.empty()) break;

			const auto keyType = VariableTypeForKey(key);

			// If we didn't find a variable key at this [, we keep searching for previous [. This is not
			// ideal and we should figure out a way to avoid this in the future.
			if (!keyType) continue;

			auto replaceFoundValue = [&](UString value)
			{
				if (keyType == VariableType::Ampersand || keyType == VariableType::Hash)
				{
					if (depth < maxRecursionDepth)
					{
						ExpandSectionVariables(value, currentSection, monitorVariableMode, expandMode, meter, depth + 1);
					}
					else if (ContainsKeyedSectionVariable(value))
					{
						const WCHAR* sectionName = currentSection ? currentSection->GetOriginalName().c_str() : USTR("");
						LogErrorSF(m_Skin, sectionName,
							USTR("Parsing Error: Maximum variable recursion depth reached (%i) in string: %s"), maxRecursionDepth, value.c_str());
					}
				}

				str.replace(start, end - start + 1, value);
				found = true;
				replaced = true;

				// Resume after the inserted value. Any replacement parsing was handled above.
				end = start + value.length() - 1;
			};

			// Since regular variables are replaced just before section variables in most cases, we replace
			// both types at the same time in case nesting of the different types occurs. The only side effect
			// is new-style regular variables located in an action will now be "dynamic" just like section
			// variables.
			//  Special case 1: Mouse variables cannot be used in the outer part of a nested variable. This is
			//    because mouse variables are parsed and replaced before the other new-style variables.
			//  Special case 2: Places where regular variables need to be parsed without any section variables
			//    parsed afterward. One example is when "@Include" is parsed.
			//  Special case 3: Always process escaped character references.
			if (keyType == VariableType::Ampersand && expandMode == VariableExpandMode::AllKeys)
			{
				Measure* measure = GetMeasure(variable);
				if (measure)
				{
					const UStringView value = measure->GetStringOrFormattedValue(AUTOSCALE_OFF, 1.0, -1, false);
					replaceFoundValue(UString(value));
					break;
				}
				else
				{
					if (auto foundValue = GetSectionVariable(variable, currentSection, &delayedLogEntry))
					{
						replaceFoundValue(std::move(*foundValue));
						break;
					}
				}
			}
			else if (keyType == VariableType::Hash && (expandMode == VariableExpandMode::AllKeys || expandMode == VariableExpandMode::HashOnly))
			{
				UString value;
				if (GetVariable(variable, value, currentSection, monitorVariableMode, true))
				{
					replaceFoundValue(std::move(value));
					break;
				}
			}
			else if (keyType == VariableType::Percent && (expandMode == VariableExpandMode::AllKeys || expandMode == VariableExpandMode::HashOnly))
			{
				const UString name(variable);
				WCHAR buffer[4096];
				SetLastError(ERROR_SUCCESS);
				const DWORD length = GetEnvironmentVariable(name.c_str(), buffer, _countof(buffer));
				if (length < _countof(buffer) && (length != 0 || GetLastError() == ERROR_SUCCESS))
				{
					replaceFoundValue(UString(buffer, length));
					break;
				}
			}
			else if (keyType == VariableType::Dollar)
			{
				if (expandMode == VariableExpandMode::DollarMouseOnly)
				{
					UString foundValue = GetDollarMouseVariable(variable, meter);
					if (!foundValue.empty())
					{
						replaceFoundValue(std::move(foundValue));
						break;
					}
				}
				else if (expandMode == VariableExpandMode::AllKeys)
				{
					// [$Input] has no meter name to give, so it uses the section running the action.
					Section* section = meter;
					if (!section && m_Skin) section = m_Skin->GetCurrentSection();

					if (auto foundValue = GetDollarInputVariable(variable, section))
					{
						replaceFoundValue(std::move(*foundValue));
						break;
					}

					if (const auto result = GetDollarVariable(variable))
					{
						replaceFoundValue(std::move(*result));
						break;
					}
				}
			}
			else if (keyType == VariableType::Backslash)
			{
				int base = 10;
				if (variable[0] == USTR('x') || variable[0] == USTR('X'))
				{
					base = 16;
					variable.remove_prefix(1);
					if (variable.empty()) break;
				}

				UString variableStr(variable);
				WCHAR* pch = nullptr;
				errno = 0;
				long ch = wcstol(variableStr.c_str(), &pch, base);
				if (pch == nullptr || *pch != USTR('\0') || errno == ERANGE || ch <= 0L || ch >= 0xFFFE)
				{
					// Invalid character
					break;
				}

				replaceFoundValue(UString(1, (WCHAR)ch));
				break;
			}
		}

		if (!delayedLogEntry.message.empty() && found)
		{
			// Since custom script/plugin functions can accept single brackets as parameters, it is possible that
			// the nested variable parser can produce errors when determining function names. Reset any delayed
			// messages if the variable at the starting position was found.
			delayedLogEntry = { Logger::Level::Debug, USTR(""), USTR(""), USTR("") };
		}

		++end;	// Check for the next "end" bracket after the current ending bracket
	}

	if (!delayedLogEntry.message.empty())
	{
		GetLogger().Log(&delayedLogEntry);
	}

	return replaced;
}

bool ConfigParser::ContainsKeyedSectionVariable(const UString& str)
{
	size_t pos = 0;
	while ((pos = str.find(USTR('['), pos)) != UString::npos)
	{
		++pos;
		if (pos >= str.length()) break;

		if (VariableTypeForKey(str[pos]).has_value()) return true;
	}

	return false;
}

bool ConfigParser::IsSectionVariableKey(WCHAR key)
{
	return VariableTypeForKey(key).has_value();
}

std::optional<UString> ConfigParser::GetDollarInputVariable(UStringView variable, Section* section)
{
	// Only resolves in an action of the meter being typed into, since that is the only place the
	// text it stands for exists.
	if (!section || section->GetTypeID() != TypeID<MeterTextEdit>()) return std::nullopt;

	StringParser strParser(variable);
	if (!strParser.Consume(USTR("Input"))) return std::nullopt;

	// An optional ":MatchN" selects a group of the InputFilter pattern.
	int group = 0;
	if (!strParser.IsConsumed())
	{
		if (!strParser.Consume(USTR(':')) || !strParser.Consume(USTR("Match"))) return std::nullopt;

		const auto index = strParser.ConsumeRestInt();
		if (!index.has_value() || *index < 0) return std::nullopt;

		group = *index;
	}

	// The meter's text before Prefix, Postfix and StringCase are applied, which for an editable
	// meter is exactly what the user typed.
	return ((MeterTextEdit*)section)->GetInputValue(group);
}

UString ConfigParser::GetDollarMouseVariable(UStringView variable, Meter* meter)
{
	UString result;
	StringParser strParser(variable);
	if (!strParser.Consume(USTR("Mouse"))) return result;

	WCHAR buffer[16] = { 0 };
	POINT pt = { 0 };
	GetCursorPos(&pt);
	if (m_Skin)
	{
		pt = m_Skin->PhysicalToRelativeLogical(pt);
	}

	if (strParser.Consume(USTR("X")))
	{
		int xOffset = meter ? meter->GetX() : 0;
		if (strParser.ConsumeRest(USTR(":%")))
		{
			double width = (meter ? meter->GetW() : m_Skin->GetW());
			xOffset = (int)(((pt.x - xOffset + 1) / width) * 100.0);
			_itow_s(xOffset, buffer, 10);
			result = buffer;
		}
		else if (strParser.IsConsumed())
		{
			_itow_s(pt.x - xOffset, buffer, 10);
			result = buffer;
		}
	}
	else if (strParser.Consume(USTR("Y")))
	{
		int yOffset = meter ? meter->GetY() : 0;
		if (strParser.ConsumeRest(USTR(":%")))
		{
			double width = (meter ? meter->GetH() : m_Skin->GetH());
			yOffset = (int)(((pt.y - yOffset + 1) / width) * 100.0);
			_itow_s(yOffset, buffer, 10);
			result = buffer;
		}
		else if (strParser.IsConsumed())
		{
			_itow_s(pt.y - yOffset, buffer, 10);
			result = buffer;
		}
	}

	return result;
}

void ConfigParser::ReadString(UString& result, OptionReader& reader, IniOptionID option, UStringView defValue, ReadOptions options)
{
	ReadStringInternal(result, reader, option, defValue, options);
}

const UString* ConfigParser::FindReadStringValue(const OptionReader& reader, IniOptionID option) const
{
	const UString* value = option.IsValid() ? GetValue(reader.GetSectionID(), option) : nullptr;
	if (!value)
	{
		const auto& inheritChain = reader.GetInheritChain();
		for (auto iter = inheritChain.rbegin(); iter != inheritChain.rend(); ++iter)
		{
			value = GetValue(*iter, option);
			if (value) break;
		}
	}

	return value;
}

void ConfigParser::ProcessReadString(UString& result, OptionReader& reader, ReadOptions options, size_t firstSpecialPos, bool runNewStyle)
{
	Section* currentSection = reader.GetSection();
	if (ReplaceVariables(result, currentSection, reader.GetMonitorVariableMode(), runNewStyle, firstSpecialPos))
	{
		reader.MarkReplaced();
	}

	if (options.sectionVariables && ReplaceMeasures(result, currentSection, reader.GetMonitorVariableMode()))
	{
		reader.MarkReplaced();
	}
}

void ConfigParser::ReadStringInternal(UString& result, OptionReader& reader, IniOptionID option, UStringView defValue, ReadOptions options)
{
	reader.ClearLastReadFlags();

	const UString* value = FindReadStringValue(reader, option);
	if (!value)
	{
		result = defValue;
		reader.MarkDefaultUsed();
		return;
	}

	result = *value;
	if (result.empty()) return;

	reader.MarkValueDefined();
	if (result.size() < 3) return;

	// Without section variables, '[' only matters in [Variables] for new-style variables and
	// character references. The backward-compatible [#CURRENTSECTION] is still found through '#'.
	const bool runNewStyle = reader.GetSectionID() == IniNameRegistry::InternSection<"Variables">();
	const bool scanBrackets = options.sectionVariables || runNewStyle;
	const WCHAR* specialChars = GetVariableSpecialChars(scanBrackets);
	const size_t firstSpecialPos = result.find_first_of(specialChars);
	if (firstSpecialPos != UString::npos) ProcessReadString(result, reader, options, firstSpecialPos, runNewStyle);
}

const UString& ConfigParser::ReadString(OptionReader& reader, IniOptionID option, UStringView defValue, ReadOptions options)
{
	return ReadStringInternal(reader, option, defValue, options);
}

const UString& ConfigParser::ReadStringInternal(OptionReader& reader, IniOptionID option, UStringView defValue, ReadOptions options)
{
	static size_t s_Depth = 0;
	static std::deque<UString> s_Results;

	reader.ClearLastReadFlags();

	const UString* value = FindReadStringValue(reader, option);
	if (value)
	{
		if (value->empty()) return *value;

		reader.MarkValueDefined();

		if (value->size() < 3) return *value;

		// Without section variables, '[' only matters in [Variables] for new-style variables and
		// character references. The backward-compatible [#CURRENTSECTION] is still found through '#'.
		const bool runNewStyle = reader.GetSectionID() == IniNameRegistry::InternSection<"Variables">();
		const bool scanBrackets = options.sectionVariables || runNewStyle;
		const WCHAR* specialChars = GetVariableSpecialChars(scanBrackets);
		const size_t firstSpecialPos = value->find_first_of(specialChars);
		if (firstSpecialPos == UString::npos) return *value;

		// Custom plugin/Lua functions can re-enter ReadString() while ExpandSectionVariables() is still
		// working on an outer result, so each nested read needs its own buffer.
		UString& result = (s_Depth == s_Results.size()) ? s_Results.emplace_back() : s_Results[s_Depth];
		++s_Depth;
		auto depthGuard = Scoped([&] { --s_Depth; });

		result = *value;
		ProcessReadString(result, reader, options, firstSpecialPos, runNewStyle);
		return result;
	}

	UString& result = (s_Depth == s_Results.size()) ? s_Results.emplace_back() : s_Results[s_Depth];
	result = defValue;
	reader.MarkDefaultUsed();
	return result;
}

size_t ConfigParser::MatchEnumOption(OptionReader& reader, IniOptionID option, const WCHAR* const* names, size_t count, size_t stride, UStringView optionName)
{
	const auto* value = ReadString(reader, option, USTR("")).c_str();
	if (!*value) return count;

	for (size_t i = 0; i < count; ++i)
	{
		// |names| points at the first option's name, which EnumOption keeps at offset zero.
		const WCHAR* name = *(const WCHAR* const*)((const BYTE*)names + i * stride);
		if (_wcsicmp(value, name) == 0) return i;
	}

	LogErrorF(GetSection(reader.GetSectionID()), USTR("%.*s=%s is not valid"), (int)optionName.size(), optionName.data(), value);
	return count;
}

void ConfigParser::AddSection(Section* section)
{
	if (section)
	{
		m_Sections[StrToUpper(section->GetOriginalName())] = section;
	}
}

Section* ConfigParser::GetSection(UStringView name)
{
	auto iter = m_Sections.find(StrToUpper(name));
	if (iter != m_Sections.end())
	{
		return (*iter).second;
	}

	return nullptr;
}

Section* ConfigParser::GetSection(IniSectionID id)
{
	for (const auto& section : m_Sections)
	{
		if (section.second->GetSectionID() == id) return section.second;
	}
	return nullptr;
}

UStringView ConfigParser::FindSectionName(IniSectionID id) const
{
	for (const auto& section : m_Sections)
	{
		if (section.second->GetSectionID() == id) return section.second->GetOriginalName();
	}
	for (const auto& name : m_SectionNames)
	{
		const auto sectionID = IniNameRegistry::FindSection(name);
		if (sectionID && *sectionID == id) return name;
	}
	return {};
}

Measure* ConfigParser::GetMeasure(UStringView name)
{
	Section* section = GetSection(name);
	return (section && section->GetBaseTypeID() == TypeID<Measure>()) ? (Measure*)section : nullptr;
}

Meter* ConfigParser::GetMeter(UStringView name)
{
	Section* section = GetSection(name);
	return (section && section->GetBaseTypeID() == TypeID<Meter>()) ? (Meter*)section : nullptr;
}

int ConfigParser::ReadInt(OptionReader& reader, IniOptionID option, int defValue, UStringView optionName)
{
	const UString& result = ReadString(reader, option, USTR(""));

	if (!reader.GetLastDefaultUsed())
	{
		const WCHAR* str = result.c_str();
		if (*str == USTR('('))
		{
			double dblValue = 0.0;
			const WCHAR* errMsg = GetMathParser().CheckedParse(str, &dblValue);
			if (!errMsg)
			{
				return (int)dblValue;
			}

			LogFormulaKeyError(m_Skin, errMsg, reader.GetSectionName(), optionName);
		}
		else if (*str)
		{
			errno = 0;
			int intValue = wcstol(str, nullptr, 10);
			if (errno != ERANGE)
			{
				return intValue;
			}
		}
	}

	return defValue;
}

uint32_t ConfigParser::ReadUInt(OptionReader& reader, IniOptionID option, uint32_t defValue, UStringView optionName)
{
	const UString& result = ReadString(reader, option, USTR(""));

	if (!reader.GetLastDefaultUsed())
	{
		const WCHAR* str = result.c_str();
		if (*str == USTR('('))
		{
			double dblValue = 0.0;
			const WCHAR* errMsg = GetMathParser().CheckedParse(str, &dblValue);
			if (!errMsg)
			{
				return (uint32_t)dblValue;
			}

			LogFormulaKeyError(m_Skin, errMsg, reader.GetSectionName(), optionName);
		}
		else if (*str)
		{
			errno = 0;
			uint32_t uintValue = wcstoul(str, nullptr, 10);
			if (errno != ERANGE)
			{
				return uintValue;
			}
		}
	}

	return defValue;
}

uint64_t ConfigParser::ReadUInt64(OptionReader& reader, IniOptionID option, uint64_t defValue, UStringView optionName)
{
	const UString& result = ReadString(reader, option, USTR(""));

	if (!reader.GetLastDefaultUsed())
	{
		const WCHAR* str = result.c_str();
		if (*str == USTR('('))
		{
			double dblValue = 0.0;
			const WCHAR* errMsg = GetMathParser().CheckedParse(str, &dblValue);
			if (!errMsg)
			{
				return (uint64_t)dblValue;
			}

			LogFormulaKeyError(m_Skin, errMsg, reader.GetSectionName(), optionName);
		}
		else if (*str)
		{
			errno = 0;
			uint64_t uint64Value = _wcstoui64(str, nullptr, 10);
			if (errno != ERANGE)
			{
				return uint64Value;
			}
		}
	}

	return defValue;
}

double ConfigParser::ReadFloat(OptionReader& reader, IniOptionID option, double defValue, UStringView optionName)
{
	const UString& result = ReadString(reader, option, USTR(""));

	if (!reader.GetLastDefaultUsed())
	{
		double value = 0.0;
		const WCHAR* str = result.c_str();
		if (*str == USTR('('))
		{
			const WCHAR* errMsg = GetMathParser().CheckedParse(str, &value);
			if (!errMsg)
			{
				return value;
			}

			LogFormulaKeyError(m_Skin, errMsg, reader.GetSectionName(), optionName);
		}
		else if (*str)
		{
			errno = 0;
			value = wcstod(str, nullptr);
			if (errno != ERANGE)
			{
				return value;
			}
		}
	}

	return defValue;
}

// Returns true if the formula was read successfully, false for failure.
bool ConfigParser::ParseFormula(UStringView formula, double* resultValue)
{
	// Formulas must be surrounded by parenthesis
	if (!formula.empty() && formula.front() == USTR('(') && formula.back() == USTR(')'))
	{
		const WCHAR* errMsg = GetMathParser().CheckedParse(formula, resultValue);
		if (errMsg != nullptr)
		{
			LogErrorF(m_Skin, USTR("Formula: %s: %.*s"), errMsg, (int)formula.length(), formula.data());
			return false;
		}

		return true;
	}

	return false;
}

// Strips any trailing modifiers before evaluating a formula, then
//  appends the trailing modifiers for further processing.
UString ConfigParser::ParseFormulaWithModifiers(const UString& formula)
{
	UString modifiers;
	double value = 0.0;

	const size_t pos = formula.find_last_of(USTR(')'));
	if (pos != UString::npos)
	{
		modifiers = formula.substr(pos + 1);  // can be empty!
		if (ParseFormula(UStringView(formula).substr(0, pos + 1), &value))
		{
			WCHAR buffer[128] = { 0 };
			int bufferLen = _snwprintf_s(buffer, _TRUNCATE, USTR("%lf"), value);
			Measure::RemoveTrailingZero(buffer, bufferLen);
			modifiers.insert(0, buffer);  // Insert the "value" in front of the modifiers.
			return modifiers;
		}
	}

	return formula;
}

Gfx::Color ConfigParser::ReadColor(OptionReader& reader, IniOptionID option, const Gfx::Color& defValue)
{
	const UString& result = ReadString(reader, option, USTR(""));

	return (reader.GetLastDefaultUsed() || result.empty()) ? defValue : ParseColor(result.c_str());
}

Gfx::Rect ConfigParser::ReadRect(OptionReader& reader, IniOptionID option, const Gfx::Rect& defValue)
{
	const UString& result = ReadString(reader, option, USTR(""));

	return reader.GetLastDefaultUsed() ? defValue : ParseRect(result.c_str());
}

RECT ConfigParser::ReadRECT(OptionReader& reader, IniOptionID option, const RECT& defValue)
{
	const UString& result = ReadString(reader, option, USTR(""));

	RECT r = { 0 };
	if (reader.GetLastDefaultUsed())
	{
		r = defValue;
	}
	else
	{
		r = ParseRECT(result.c_str());
	}
	return r;
}

const MathParser& ConfigParser::GetMathParser() const
{
	static MathParser s_MathParser;
	return m_Skin ? m_Skin->GetMathParser() : s_MathParser;
}

double ConfigParser::ParseDouble(LPCTSTR str, double defValue)
{
	return ParseUtil::ParseDouble(str, defValue, GetMathParser(), LogFormulaError);
}

int ConfigParser::ParseInt(LPCTSTR str, int defValue)
{
	return ParseUtil::ParseInt(str, defValue, GetMathParser(), LogFormulaError);
}

double ConfigParser::ParseDouble(UStringView str, double defValue)
{
	return ParseUtil::ParseDouble(str, defValue, GetMathParser(), LogFormulaError);
}

int ConfigParser::ParseInt(UStringView str, int defValue)
{
	return ParseUtil::ParseInt(str, defValue, GetMathParser(), LogFormulaError);
}

uint32_t ConfigParser::ParseUInt(LPCTSTR str, uint32_t defValue)
{
	return ParseUtil::ParseUInt(str, defValue, GetMathParser(), LogFormulaError);
}

uint64_t ConfigParser::ParseUInt64(LPCTSTR str, uint64_t defValue)
{
	return ParseUtil::ParseUInt64(str, defValue, GetMathParser(), LogFormulaError);
}

Gfx::Color ConfigParser::ParseColor(LPCTSTR str)
{
	return ParseUtil::ParseColor(str, GetMathParser(), LogFormulaError);
}

Gfx::Color ConfigParser::ParseColor(UStringView str)
{
	return ParseUtil::ParseColor(str, GetMathParser(), LogFormulaError);
}

Gfx::Rect ConfigParser::ParseRect(LPCTSTR str)
{
	return ParseUtil::ParseRect(str, GetMathParser(), LogFormulaError);
}

RECT ConfigParser::ParseRECT(LPCTSTR str)
{
	return ParseUtil::ParseRECT(str, GetMathParser(), LogFormulaError);
}

void ConfigParser::ReadIniFile(const UString& iniFile, LPCTSTR skinSection, int depth)
{
	if (depth > 100)	// Is 100 enough to assume the include loop never ends?
	{
		GetRainmeter().ShowMessage(nullptr, GetString(IDS_IncludeInfiniteLoop), MB_OK | MB_ICONERROR);
		return;
	}

	const auto text = IniFile::ReadFileText(iniFile);
	if (!text)
	{
		LogErrorF(m_Skin, USTR("Unable to read file: %s"), iniFile.c_str());
		return;
	}

	if (std::find_if(m_IniFiles.begin(), m_IniFiles.end(), [&](const UString& file)
		{ return _wcsicmp(file.c_str(), iniFile.c_str()) == 0; }) == m_IniFiles.end())
	{
		m_IniFiles.push_back(iniFile);
	}

	if (GetRainmeter().GetDebug()) LogDebugF(m_Skin, USTR("Reading file: %s"), iniFile.c_str());

	// Walked twice, because every section has to be registered before any key is read, and an
	// @Include is a key. That is what puts an included file's sections between the section holding
	// the @Include and the one after it, which is the order the meters and measures are created in.
	size_t sectionCount = 0;

	if (skinSection != nullptr)
	{
		// Special case: only "Rainmeter" and the specified section of "Rainmeter.ini" are read, and
		// both names are registered whether the file contains them or not.
		sectionCount = 2;
		if (depth == 0)
		{
			m_SectionNames.push_back(USTR("Rainmeter"));
			m_SectionNames.push_back(skinSection);
		}
	}
	else
	{
		ankerl::unordered_dense::set<IniSectionID> fileSections;
		text->Parse(
			[&](UStringView name)
			{
				const auto sectionID = IniNameRegistry::InternSection(name);
				if (!sectionID.IsValid()) return;

				// Only the first of duplicate sections can be read, as in the profile API.
				const auto& [iter, inserted] = fileSections.insert(sectionID);
				if (!inserted) return;

				++sectionCount;
				if (m_FoundSections.insert(sectionID).second)
				{
					m_SectionNames.insert(m_SectionNamesInsertPos, UString(name));
				}
			});
	}

	ankerl::unordered_dense::set<IniSectionID> fileSections;
	ankerl::unordered_dense::set<IniOptionID> sectionOptions;

	const auto rainmeterID = IniNameRegistry::InternSection<"Rainmeter">();
	const auto variablesID = IniNameRegistry::InternSection<"Variables">();
	const auto metadataID = IniNameRegistry::InternSection<"Metadata">();
	const auto skinID = skinSection ? IniNameRegistry::InternSection(skinSection) : IniSectionID{};

	UString sectionName;
	IniSectionID sectionID;

	size_t sectionsSeen = 0;
	size_t sectionIndex = 0;
	bool readSection = false;
	bool resetInsertPos = true;
	bool isVariables = false;
	bool isMetadata = false;

	text->Parse(
		[&](UStringView name)
		{
			readSection = false;
			sectionOptions.clear();
			sectionID = {};

			const auto foundSectionID = IniNameRegistry::FindSection(name);
			if (!foundSectionID) return;
			sectionID = *foundSectionID;

			// Grouped exactly as the pass above grouped them, so that the numbering matches.
			if (!fileSections.insert(sectionID).second) return;

			sectionIndex = sectionsSeen++;
			resetInsertPos = true;
			sectionName = name;

			const bool isRainmeter = sectionID == rainmeterID;
			if (skinSection != nullptr)
			{
				if (!isRainmeter && sectionID != skinID) return;

				// Ordered as the special case above lists them, not as the file happens to.
				sectionIndex = isRainmeter ? 0 : 1;
			}

			isVariables = sectionID == variablesID;
			isMetadata = skinSection == nullptr && !isVariables && sectionID == metadataID;
			readSection = true;
		},
		[&](UStringView option, UStringView value)
		{
			if (!readSection || option.empty()) return;

			const auto optionID = IniNameRegistry::InternOption(option);
			if (!optionID.IsValid()) return;

			// Only the first of duplicate options can be read.
			if (!sectionOptions.insert(optionID).second) return;

			if (option.length() >= 8 && _wcsnicmp(option.data(), USTR("@Include"), 8) == 0)
			{
				if (value.empty()) return;

				UString include(value);
				ReadVariables();
				ReplaceVariables(include, true);
				if (!PathUtil::IsAbsolute(include))
				{
					// Relative to the ini folder
					include.insert(0, PathUtil::GetFolderFromFilePath(iniFile));
				}

				// The included file's sections belong right after the section the @Include is in, and
				// only the first @Include of a section moves the position.
				if (resetInsertPos)
				{
					if (sectionIndex + 1 == sectionCount)  // The @Include is in the last section
					{
						m_SectionNamesInsertPos = m_SectionNames.end();
						resetInsertPos = false;
					}
					else
					{
						for (auto it = m_SectionNames.cbegin(); it != m_SectionNames.cend(); ++it)
						{
							if (_wcsicmp(it->c_str(), sectionName.c_str()) == 0)
							{
								m_SectionNamesInsertPos = ++it;
								resetInsertPos = false;
								break;
							}
						}
					}
				}

				// Saved in case the included file also uses an @Include
				auto prevInsertPos = m_SectionNamesInsertPos;

				ReadIniFile(include, skinSection, depth + 1);
				m_SectionNamesInsertPos = prevInsertPos;
				return;
			}

			if (isMetadata) return;

			m_Values.insert_or_assign(MakeIniValueID(sectionID, optionID), UString(value));

			if (isVariables) m_ListVariables.emplace_back(option);
		});
}

const UString* ConfigParser::GetValue(UStringView section, UStringView option) const
{
	const auto sectionID = IniNameRegistry::FindSection(section);
	if (!sectionID) return nullptr;

	const auto optionID = IniNameRegistry::FindOption(option);
	return optionID ? GetValue(*sectionID, *optionID) : nullptr;
}

IniSectionID ConfigParser::FindSectionID(UStringView section) const
{
	const auto id = IniNameRegistry::FindSection(section);
	return id ? *id : IniSectionID{};
}

IniOptionID ConfigParser::FindOptionID(UStringView option) const
{
	const auto id = IniNameRegistry::FindOption(option);
	return id ? *id : IniOptionID{};
}

const UString* ConfigParser::GetValue(IniSectionID section, IniOptionID option) const
{
	auto iter = m_Values.find(MakeIniValueID(section, option));
	return iter != m_Values.end() ? &iter->second : nullptr;
}

void ConfigParser::SetValue(UStringView section, UStringView option, UString value)
{
	const auto sectionID = IniNameRegistry::InternSection(section);
	const auto optionID = IniNameRegistry::InternOption(option);
	if (!sectionID.IsValid() || !optionID.IsValid()) return;

	SetValue(sectionID, optionID, std::move(value));
}

void ConfigParser::SetValue(IniSectionID section, IniOptionID option, UString value)
{
	if (!section.IsValid() || !option.IsValid()) return;
	m_Values[MakeIniValueID(section, option)] = std::move(value);
}

void ConfigParser::DeleteValue(UStringView section, UStringView option)
{
	const auto sectionID = IniNameRegistry::FindSection(section);
	if (!sectionID) return;

	const auto optionID = IniNameRegistry::FindOption(option);
	if (!optionID) return;

	DeleteValue(*sectionID, *optionID);
}

void ConfigParser::DeleteValue(IniSectionID section, IniOptionID option)
{
	if (!section.IsValid() || !option.IsValid()) return;
	auto iter = m_Values.find(MakeIniValueID(section, option));
	if (iter != m_Values.end()) m_Values.erase(iter);
}
