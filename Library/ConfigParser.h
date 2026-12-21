// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/WinTypes.h"
#include "../Common/WideString.h"
#include "../Common/Gfx/Types.h"
#include "IniNameRegistry.h"
#include <cstdint>
#include <list>
#include <optional>
#include "../Common/String.h"
#include <vector>

class MathParser;
class Rainmeter;
class Skin;
class Section;
class Measure;
class Meter;

enum class VariableExpandMode : BYTE
{
	AllKeys,
	HashOnly,
	DollarMouseOnly
};

struct ConfigReadOptions
{
	bool sectionVariables = true;
};

class ConfigParser
{
public:
	using ReadOptions = ConfigReadOptions;

	template<typename T>
	struct EnumOption
	{
		const WCHAR* name;
		T value;
	};

	enum class MonitorVariableMode : BYTE
	{
		DEFAULT_LOGICAL,
		FORCE_PHYSICAL
	};

	enum class ReadOptionInheritMode
	{
		InheritOnly,
		InheritAndMeterStyle,
		None
	};

	// Keeps the section's original name and interned ID available while its options are read. The
	// name is used for section variables and diagnostics, while numeric lookups use the ID. Use
	// GetInheritableOptionReader() when missing options should also come from @Inherit or
	// MeterStyle.
	class OptionReader
	{
	public:
		OptionReader(const OptionReader& other) = delete;
		OptionReader& operator=(OptionReader other) = delete;

		bool GetLastReplaced() { return m_LastReplaced; }
		bool GetLastDefaultUsed() { return m_LastDefaultUsed; }
		bool GetLastValueDefined() { return m_LastValueDefined; }

		UStringView FindSectionName() { return m_Parser.FindSectionName(m_SectionID); }

		void SetMonitorVariableMode(MonitorVariableMode mode) { m_MonitorVariableMode = mode; }

		// Reads into |result|. Prefer this where the value is kept.
		void ReadString(UString& result, IniOptionID option, UStringView defValue, ReadOptions options = {}) { m_Parser.ReadString(result, *this, option, defValue, options); }
		void ReadString(UString& result, UStringView option, UStringView defValue, ReadOptions options = {}) { ReadString(result, m_Parser.FindOptionID(option), defValue, options); }
		template<FixedWString Name> void ReadString(UString& result, UStringView defValue = {}, ReadOptions options = {}) { ReadString(result, IniNameRegistry::InternOption<Name>(), defValue, options); }

		// The returned reference is good only until the next ReadString() at the same nesting depth
		// or until parser values are modified. Copy it to keep it; no argument may point into it.
		const UString& ReadString(IniOptionID option, UStringView defValue = {}, ReadOptions options = {}) { return m_Parser.ReadString(*this, option, defValue, options); }
		const UString& ReadString(UStringView option, UStringView defValue = {}, ReadOptions options = {}) { return ReadString(m_Parser.FindOptionID(option), defValue, options); }
		template<FixedWString Name> const UString& ReadString(UStringView defValue = {}, ReadOptions options = {}) { return ReadString(IniNameRegistry::InternOption<Name>(), defValue, options); }

		void ReadActionString(UString& result, IniOptionID option, UStringView defValue = {}) { ReadString(result, option, defValue, { .sectionVariables = false }); }
		void ReadActionString(UString& result, UStringView option, UStringView defValue = {}) { ReadActionString(result, m_Parser.FindOptionID(option), defValue); }
		template<FixedWString Name> void ReadActionString(UString& result, UStringView defValue = {}) { ReadActionString(result, IniNameRegistry::InternOption<Name>(), defValue); }
		const UString& ReadActionString(IniOptionID option, UStringView defValue = {}) { return ReadString(option, defValue, { .sectionVariables = false }); }
		const UString& ReadActionString(UStringView option, UStringView defValue = {}) { return ReadActionString(m_Parser.FindOptionID(option), defValue); }
		template<FixedWString Name> const UString& ReadActionString(UStringView defValue = {}) { return ReadActionString(IniNameRegistry::InternOption<Name>(), defValue); }

		template<typename T, size_t N> T ReadEnum(UStringView option, T defValue, const EnumOption<T> (&options)[N]) { return m_Parser.ReadEnum(*this, m_Parser.FindOptionID(option), defValue, options, option); }
		template<FixedWString Name, typename T, size_t N> T ReadEnum(T defValue, const EnumOption<T> (&options)[N]) { return m_Parser.ReadEnum(*this, IniNameRegistry::InternOption<Name>(), defValue, options, Name.View()); }

		bool ReadBool(UStringView option, bool defValue) { return m_Parser.ReadBool(*this, m_Parser.FindOptionID(option), defValue, option); }
		template<FixedWString Name> bool ReadBool(bool defValue) { return m_Parser.ReadBool(*this, IniNameRegistry::InternOption<Name>(), defValue, Name.View()); }

		int ReadInt(UStringView option, int defValue) { return m_Parser.ReadInt(*this, m_Parser.FindOptionID(option), defValue, option); }
		template<FixedWString Name> int ReadInt(int defValue) { return m_Parser.ReadInt(*this, IniNameRegistry::InternOption<Name>(), defValue, Name.View()); }

		uint32_t ReadUInt(UStringView option, uint32_t defValue) { return m_Parser.ReadUInt(*this, m_Parser.FindOptionID(option), defValue, option); }
		template<FixedWString Name> uint32_t ReadUInt(uint32_t defValue) { return m_Parser.ReadUInt(*this, IniNameRegistry::InternOption<Name>(), defValue, Name.View()); }

		uint64_t ReadUInt64(UStringView option, uint64_t defValue) { return m_Parser.ReadUInt64(*this, m_Parser.FindOptionID(option), defValue, option); }
		template<FixedWString Name> uint64_t ReadUInt64(uint64_t defValue) { return m_Parser.ReadUInt64(*this, IniNameRegistry::InternOption<Name>(), defValue, Name.View()); }

		double ReadFloat(UStringView option, double defValue) { return m_Parser.ReadFloat(*this, m_Parser.FindOptionID(option), defValue, option); }
		template<FixedWString Name> double ReadFloat(double defValue) { return m_Parser.ReadFloat(*this, IniNameRegistry::InternOption<Name>(), defValue, Name.View()); }

		Gfx::Color ReadColor(IniOptionID option, const Gfx::Color& defValue) { return m_Parser.ReadColor(*this, option, defValue); }
		Gfx::Color ReadColor(UStringView option, const Gfx::Color& defValue) { return ReadColor(m_Parser.FindOptionID(option), defValue); }
		template<FixedWString Name> Gfx::Color ReadColor(const Gfx::Color& defValue) { return ReadColor(IniNameRegistry::InternOption<Name>(), defValue); }

		Gfx::Rect ReadRect(IniOptionID option, const Gfx::Rect& defValue) { return m_Parser.ReadRect(*this, option, defValue); }
		Gfx::Rect ReadRect(UStringView option, const Gfx::Rect& defValue) { return ReadRect(m_Parser.FindOptionID(option), defValue); }
		template<FixedWString Name> Gfx::Rect ReadRect(const Gfx::Rect& defValue) { return ReadRect(IniNameRegistry::InternOption<Name>(), defValue); }

		RECT ReadRECT(IniOptionID option, const RECT& defValue) { return m_Parser.ReadRECT(*this, option, defValue); }
		RECT ReadRECT(UStringView option, const RECT& defValue) { return ReadRECT(m_Parser.FindOptionID(option), defValue); }
		template<FixedWString Name> RECT ReadRECT(const RECT& defValue) { return ReadRECT(IniNameRegistry::InternOption<Name>(), defValue); }

	private:
		friend class ConfigParser;

		OptionReader(ConfigParser& parser, Section* section, UStringView sectionName, IniSectionID sectionID, ReadOptionInheritMode inheritMode);

		void ClearLastReadFlags() { m_LastReplaced = false; m_LastDefaultUsed = false; m_LastValueDefined = false; }
		void MarkReplaced() { m_LastReplaced = true; }
		void MarkDefaultUsed() { m_LastDefaultUsed = true; }
		void MarkValueDefined() { m_LastValueDefined = true; }

		const std::vector<IniSectionID>& GetInheritChain() const { return m_InheritChain; }
		Section* GetSection() const { return m_Section; }
		UStringView GetSectionName() const { return m_SectionName; }
		IniSectionID GetSectionID() const { return m_SectionID; }
		MonitorVariableMode GetMonitorVariableMode() const { return m_MonitorVariableMode; }

		ConfigParser& m_Parser;
		std::vector<IniSectionID> m_InheritChain;
		bool m_LastReplaced = false;
		bool m_LastDefaultUsed = false;
		bool m_LastValueDefined = false;
		MonitorVariableMode m_MonitorVariableMode = MonitorVariableMode::DEFAULT_LOGICAL;
		Section* m_Section;
		UStringView m_SectionName;
		IniSectionID m_SectionID;
	};

	ConfigParser();
	~ConfigParser();

	ConfigParser(const ConfigParser& other) = delete;
	ConfigParser& operator=(ConfigParser other) = delete;

	OptionReader GetOptionReader(UStringView sectionName, IniSectionID sectionID);
	OptionReader GetOptionReader(Section* section);
	OptionReader GetInheritableOptionReader(UStringView sectionName, IniSectionID sectionID, bool allowMeterStyle = false);
	OptionReader GetInheritableOptionReader(UStringView sectionName, IniSectionID sectionID, bool allowMeterStyle, Section* section);
	OptionReader GetInheritableOptionReader(Section* section, bool allowMeterStyle = false);

	void Initialize(const UString& filename, Skin* skin = nullptr, LPCTSTR skinSection = nullptr);
	void SetSyntaxVersion(int version) { m_SyntaxVersion = version; }
	int GetSyntaxVersion() const { return m_SyntaxVersion; }

	void AddSection(Section* section);
	void ClearSections() { m_Sections.clear(); }

	Section* GetSection(UStringView name);
	Section* GetSection(IniSectionID id);
	UStringView FindSectionName(IniSectionID id) const;
	Measure* GetMeasure(UStringView name);
	Meter* GetMeter(UStringView name);

	bool GetVariable(UStringView strVariable, UString& strValue, bool isNewStyle = false);
	const UString* GetVariableOriginalName(const UString& strVariable);
	void SetVariable(UStringView strVariable, UStringView strValue);
	const StringMap<UString>& GetVariables() { return m_Variables; }
	const UString* GetValue(UStringView section, UStringView option) const;
	const UString* GetValue(IniSectionID section, IniOptionID option) const;
	void SetValue(IniSectionID section, IniOptionID option, UString value);
	void SetValue(UStringView section, UStringView option, UString value);
	void DeleteValue(IniSectionID section, IniOptionID option);
	void DeleteValue(UStringView section, UStringView option);

	bool ParseFormula(UStringView formula, double* resultValue);
	UString ParseFormulaWithModifiers(const UString& formula);

	const std::vector<UString>& GetIniFiles() const { return m_IniFiles; }
	const std::list<UString>& GetSectionNames() { return m_SectionNames; }

	bool ReplaceVariables(UString& result, bool isNewStyle = false);
	bool ReplaceMeasures(UString& result);
	std::optional<UString> GetDollarVariable(UStringView variableStr);

	bool ExpandSectionVariables(UString& result, const VariableExpandMode expandMode, Meter* meter = nullptr, int depth = 0, size_t start = 0);
	bool ContainsKeyedSectionVariable(const UString& str);
	static bool IsSectionVariableKey(WCHAR key);
	UString GetDollarMouseVariable(UStringView variable, Meter* meter);

	// Resolves [$Input] against an editable String meter. Returns a value rather than a bool so
	// that an empty field expands to nothing instead of being left as a literal.
	std::optional<UString> GetDollarInputVariable(UStringView variable, Section* section);

	// Returns the skin's math parser, or a skinless one if the parser is not tied to a skin.
	const MathParser& GetMathParser() const;

	double ParseDouble(LPCTSTR str, double defValue);
	int ParseInt(LPCTSTR str, int defValue);
	double ParseDouble(UStringView str, double defValue);
	int ParseInt(UStringView str, int defValue);
	uint32_t ParseUInt(LPCTSTR str, uint32_t defValue);
	uint64_t ParseUInt64(LPCTSTR str, uint64_t defValue);
	Gfx::Color ParseColor(LPCTSTR str);
	Gfx::Color ParseColor(UStringView str);
	Gfx::Rect ParseRect(LPCTSTR str);
	RECT ParseRECT(LPCTSTR str);

private:
	void ReadString(UString& result, OptionReader& reader, IniOptionID option, UStringView defValue, ReadOptions options = {});
	const UString& ReadString(OptionReader& reader, IniOptionID option, UStringView defValue = {}, ReadOptions options = {});

	template<typename T, size_t N>
	T ReadEnum(OptionReader& reader, IniOptionID option, T defValue, const EnumOption<T> (&options)[N], UStringView optionName)
	{
		const size_t index = MatchEnumOption(reader, option, &options[0].name, N, sizeof(EnumOption<T>), optionName);
		return index < N ? options[index].value : defValue;
	}

	bool ReadBool(OptionReader& reader, IniOptionID option, bool defValue, UStringView optionName) { return ReadInt(reader, option, (int)defValue, optionName) != 0; }
	int ReadInt(OptionReader& reader, IniOptionID option, int defValue, UStringView optionName);
	uint32_t ReadUInt(OptionReader& reader, IniOptionID option, uint32_t defValue, UStringView optionName);
	uint64_t ReadUInt64(OptionReader& reader, IniOptionID option, uint64_t defValue, UStringView optionName);
	double ReadFloat(OptionReader& reader, IniOptionID option, double defValue, UStringView optionName);
	Gfx::Color ReadColor(OptionReader& reader, IniOptionID option, const Gfx::Color& defValue);
	Gfx::Rect ReadRect(OptionReader& reader, IniOptionID option, const Gfx::Rect& defValue);
	RECT ReadRECT(OptionReader& reader, IniOptionID option, const RECT& defValue);

	void ReadVariables();

	static UString GetFolder(const UString& path);
	static std::optional<UString> ReadEnvironmentVariable(UStringView variable);
	static UString EncodeVariableUrl(UString value);
	static bool IsAbsolute(const UString& path);
	void ReportIncludeLoop(const UString& iniFile);
	void LogReadingFile(const UString& iniFile);
	void ReadIniFile(const UString& iniFile, LPCTSTR skinSection = nullptr, int depth = 0);

	std::optional<UString> GetSectionVariable(UStringView variableStr, Section* currentSection = nullptr, void* logEntry = nullptr);

	std::optional<UString> GetBuiltInVariable(UStringView variableStr, Section* currentSection);
	std::optional<UString> GetCurrentConfigVariable(UStringView variableStr);
	std::optional<UString> GetDollarSkinVariable(UStringView variableStr);
	std::optional<UString> GetDollarDisplayVariable(UStringView variableStr);
	std::optional<UString> GetMonitorVariable(UStringView variableStr, MonitorVariableMode monitorVariableMode);

	bool GetVariable(UStringView strVariable, UString& strValue, Section* currentSection, MonitorVariableMode monitorVariableMode, bool isNewStyle = false);
	const WCHAR* GetVariableSpecialChars(bool withBracket) const;
	bool ReplaceVariables(UString& result, Section* currentSection, MonitorVariableMode monitorVariableMode, bool isNewStyle = false, std::optional<size_t> firstSpecialPos = std::nullopt);
	bool ReplaceMeasures(UString& result, Section* currentSection, MonitorVariableMode monitorVariableMode);
	bool ExpandSectionVariables(UString& result, Section* currentSection, MonitorVariableMode monitorVariableMode, const VariableExpandMode expandMode, Meter* meter = nullptr, int depth = 0, size_t start = 0);

	const UString* FindReadStringValue(const OptionReader& reader, IniOptionID option) const;
	void ProcessReadString(UString& result, OptionReader& reader, ReadOptions options, size_t firstSpecialPos, bool runNewStyle);
	void ReadStringInternal(UString& result, OptionReader& reader, IniOptionID option, UStringView defValue, ReadOptions options);
	const UString& ReadStringInternal(OptionReader& reader, IniOptionID option, UStringView defValue, ReadOptions options);
	IniSectionID FindSectionID(UStringView section) const;
	IniOptionID FindOptionID(UStringView option) const;
	size_t MatchEnumOption(OptionReader& reader, IniOptionID option, const WCHAR* const* names, size_t count, size_t stride, UStringView optionName);

	static UString StrToUpper(UStringView str) { UString strTmp(str); StrToUpperC(strTmp); return strTmp; }
	static UString& StrToUpperC(UString& str) { _wcsupr(&str[0]); return str; }

	StringMap<Section*> m_Sections;

	UString m_CurrentPath;

	std::vector<UString> m_IniFiles;
	std::list<UString> m_SectionNames;	// Ordered
	ankerl::unordered_dense::map<IniValueID, UString> m_Values;

	ankerl::unordered_dense::set<IniSectionID> m_FoundSections;
	std::list<UString> m_ListVariables;
	std::list<UString>::const_iterator m_SectionNamesInsertPos;

	StringMap<UString> m_Variables;
	StringMap<UString> m_OriginalVariableNames;

	Skin* m_Skin;
	int m_SyntaxVersion = 1;
};
