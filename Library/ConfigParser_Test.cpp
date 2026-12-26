// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "ConfigParser.h"
#include "Meter.h"
#include "MeterString.h"
#include "MeasureString.h"
#include "Skin.h"
#include "../Common/UnitTest.h"
#include "../Common/Gfx/Types.h"

class TestMeasureString : public MeasureString
{
public:
	TestMeasureString(const WCHAR* name) : MeasureString(nullptr, name) {}

	void Read(ConfigParser& parser)
	{
		Section::ReadOptions(parser, false);
	}
};

class TestMeasure : public Measure
{
public:
	TestMeasure(Skin* skin, const WCHAR* name) : Measure(skin, name) {}

	void Read(ConfigParser& parser)
	{
		Section::ReadOptions(parser, false);
	}

	void SetTestValue(double value)
	{
		m_Value = value;
	}

	virtual UINT GetTypeID() { return TypeID<TestMeasure>(); }

protected:
	virtual void UpdateValue() {}
};

class TestMeter : public Meter
{
public:
	TestMeter(Skin* skin, const WCHAR* name) : Meter(skin, name) {}

	virtual UINT GetTypeID() { return TypeID<TestMeter>(); }

	void SetBounds(int x, int y, int w, int h)
	{
		SetX(x);
		SetY(y);
		SetW(w);
		SetH(h);
	}
};

static void AddMeterToSkinForTests(Skin& skin, Meter* meter)
{
	auto& meters = const_cast<std::vector<Meter*>&>(skin.GetMeters());
	meters.push_back(meter);
	skin.GetParser().AddSection(meter);
}

static void AssertSectionVariableSelector(ConfigParser& parser, const WCHAR* section, const WCHAR* selector, const WCHAR* expected)
{
	for (const WCHAR* prefix : { USTR(""), USTR("&") })
	{
		UString value = USTR("[");
		value += prefix;
		value += section;
		value += USTR(":");
		value += selector;
		value += USTR("]");

		Assert::IsTrue(parser.ReplaceMeasures(value));
		Assert::AreEqual(expected, value.c_str());
	}
}

static void AssertInvalidSectionVariableSelector(ConfigParser& parser, const WCHAR* section, const WCHAR* selector)
{
	for (const WCHAR* prefix : { USTR(""), USTR("&") })
	{
		UString value = USTR("[");
		value += prefix;
		value += section;
		value += USTR(":");
		value += selector;
		value += USTR("]");

		const UString expected = value;
		Assert::IsFalse(parser.ReplaceMeasures(value));
		Assert::AreEqual(expected.c_str(), value.c_str());
	}
}

TEST_CLASS(Library_ConfigParser_Test)
{
public:
	TEST_METHOD(TestZoomFormulaWithoutSkin)
	{
		ConfigParser parser;
		parser.Initialize(USTR(""));
		parser.SetValue(USTR("A"), USTR("Zoom"), USTR("(Round(100*1280/1920))"));
		auto reader = parser.GetOptionReader(USTR("A"), IniNameRegistry::FindSection(USTR("A")).value());
		Assert::AreEqual(67, reader.ReadInt<"Zoom">(100));
		parser.SetValue(USTR("A"), USTR("Zoom"), USTR("(Round(100*[$DisplayW]/1920))"));
		const int zoom = reader.ReadInt<"Zoom">(-1);
		Assert::IsTrue(zoom > 0);
		parser.SetValue(USTR("A"), USTR("Zoom"), USTR("(Round(100*#SCREENAREAWIDTH#/1920))"));
		Assert::AreEqual(zoom, reader.ReadInt<"Zoom">(-1));
	}

	TEST_METHOD(TestReadFunctions)
	{
		ConfigParser parser;
		parser.Initialize(USTR(""));  // TODO: Better way to initialize without file.

		parser.SetValue(USTR("A"), USTR("String"), USTR("abc"));
		const auto sectionID = IniNameRegistry::FindSection(USTR("A")).value_or(IniSectionID{});
		auto reader = parser.GetOptionReader(USTR("A"), sectionID);
		Assert::AreEqual(reader.ReadString(USTR("String"), USTR("")).c_str(), USTR("abc"));
		Assert::AreEqual(reader.ReadString(USTR("StringNA"), USTR("def")).c_str(), USTR("def"));

		parser.SetValue(USTR("A"), USTR("Number"), USTR("2"));
		Assert::AreEqual(reader.ReadInt(USTR("Number"), 0), 2);

		parser.SetValue(USTR("A"), USTR("NumberFloat"), USTR("1.23"));
		Assert::AreEqual(reader.ReadFloat(USTR("NumberFloat"), 0.0), 1.23);

		parser.SetValue(USTR("A"), USTR("NumberU64"), USTR("18446744073709551615"));
		Assert::AreEqual(reader.ReadUInt64(USTR("NumberU64"), 0Ui64), 18446744073709551615);

		parser.SetValue(USTR("A"), USTR("Formula"), USTR("(1 + 2)"));
		Assert::AreEqual(reader.ReadInt(USTR("Formula"), 0), 3);
		Assert::AreEqual(reader.ReadUInt(USTR("Formula"), 0), 3U);
		Assert::AreEqual(reader.ReadFloat(USTR("Formula"), 0.0), 3.0);

		parser.SetValue(USTR("A"), USTR("Color1"), USTR("AABBCCDD"));
		parser.SetValue(USTR("A"), USTR("Color2"), USTR("170,187,204,221"));
		parser.SetValue(USTR("A"), USTR("Color3"), USTR("AABBCC"));
		parser.SetValue(USTR("A"), USTR("Color4"), USTR("170,187,204"));

		const Gfx::Color transparent{};
		const UINT32 abc = 0xAABBCC;

		Assert::IsTrue(reader.ReadColor(USTR("Color1"), transparent) == Gfx::Color(abc, 221.0f / 255.0f));
		Assert::IsTrue(reader.ReadColor(USTR("Color2"), transparent) == Gfx::Color(abc, 221.0f / 255.0f));
		Assert::IsTrue(reader.ReadColor(USTR("Color3"), transparent) == Gfx::Color(abc, 1.0f));
		Assert::IsTrue(reader.ReadColor(USTR("Color4"), transparent) == Gfx::Color(abc, 1.0f));

		parser.SetValue(USTR("A"), USTR("Rect"), USTR("1,2,11,22"));
		const RECT defRect = {};
		const RECT expRect = {1, 2, 11, 22};
		const RECT readRect = reader.ReadRECT(USTR("Rect"), defRect);
		Assert::AreEqual(readRect.left, expRect.left);
		Assert::AreEqual(readRect.top, expRect.top);
		Assert::AreEqual(readRect.right, expRect.right);
		Assert::AreEqual(readRect.bottom, expRect.bottom);
	}

	TEST_METHOD(TestOptionReaderInheritance)
	{
		ConfigParser parser;
		parser.Initialize(USTR(""));
		parser.SetValue(USTR("Parent"), USTR("Value"), USTR("1"));
		parser.SetValue(USTR("Child"), USTR("@Inherit"), USTR("Parent"));

		const auto childID = IniNameRegistry::FindSection(USTR("Child")).value_or(IniSectionID{});
		{
			auto reader = parser.GetOptionReader(USTR("Child"), childID);
			Assert::AreEqual(reader.ReadInt(USTR("Value"), 0), 0);
		}
		{
			auto reader = parser.GetInheritableOptionReader(USTR("Child"), childID);
			Assert::AreEqual(reader.ReadInt(USTR("Value"), 0), 1);
		}

		parser.SetValue(USTR("OtherParent"), USTR("Value"), USTR("2"));
		parser.SetValue(USTR("OtherChild"), USTR("@Inherit"), USTR("OtherParent"));
		const auto otherChildID = IniNameRegistry::FindSection(USTR("OtherChild")).value_or(IniSectionID{});
		auto reader = parser.GetInheritableOptionReader(USTR("Child"), childID);
		auto otherReader = parser.GetInheritableOptionReader(USTR("OtherChild"), otherChildID);
		Assert::AreEqual(reader.ReadInt(USTR("Value"), 0), 1);
		Assert::AreEqual(otherReader.ReadInt(USTR("Value"), 0), 2);
	}

	TEST_METHOD(TestVariables)
	{
		ConfigParser parser;
		parser.Initialize(USTR(""));

		parser.SetVariable(USTR("A"), USTR("abc"));
		parser.SetVariable(USTR("BB"), USTR("def"));
		parser.SetVariable(USTR("CCC"), USTR("#A#"));
		parser.SetVariable(USTR("Var"), USTR("Normal"));

		UString string1 = USTR("A");
		Assert::IsFalse(parser.ReplaceVariables(string1));
		Assert::AreEqual(string1.c_str(), USTR("A"));

		UString string2 = USTR("#A#");
		Assert::IsTrue(parser.ReplaceVariables(string2));
		Assert::AreEqual(string2.c_str(), USTR("abc"));

		UString string3 = USTR("#*A*#");
		Assert::IsFalse(parser.ReplaceVariables(string3));
		Assert::AreEqual(string3.c_str(), USTR("#A#"));

		UString string4 = USTR("#A##a# #*CCC*# #BB##CCC#");
		Assert::IsTrue(parser.ReplaceVariables(string4));
		Assert::AreEqual(string4.c_str(), USTR("abcabc #CCC# def#A#"));

		parser.SetValue(USTR("A"), USTR("String"), USTR("#A#"));
		const auto sectionID = IniNameRegistry::FindSection(USTR("A")).value_or(IniSectionID{});
		auto reader = parser.GetOptionReader(USTR("A"), sectionID);
		Assert::AreEqual(reader.ReadString(USTR("String"), USTR("")).c_str(), USTR("abc"));

		parser.SetValue(USTR("A"), USTR("String"), USTR("%WINDIR%"));
		Assert::AreNotEqual(reader.ReadString(USTR("String"), USTR("")).c_str(), USTR("%WINDIR%"));

		parser.SetValue(USTR("A"), USTR("String"), USTR("#Var#"));
		Assert::AreNotEqual(reader.ReadString(USTR("String"), USTR("")).c_str(), USTR("BuiltIn"));
	}

	TEST_METHOD(TestNestedVariables)
	{
		ConfigParser parser;
		parser.Initialize(USTR(""));

		parser.SetVariable(USTR("Index"), USTR("2"));
		parser.SetVariable(USTR("Var2"), USTR("Second"));
		parser.SetVariable(USTR("Name"), USTR("Var[#Index]"));
		parser.SetVariable(USTR("Command"), USTR("return '[#Var[#Index]]'"));

		UString string1 = USTR("[#Var[#Index]]");
		Assert::IsTrue(parser.ReplaceVariables(string1, true));
		Assert::AreEqual(string1.c_str(), USTR("Second"));

		UString string2 = USTR("[#[#Name]]");
		Assert::IsTrue(parser.ReplaceVariables(string2, true));
		Assert::AreEqual(string2.c_str(), USTR("Second"));

		UString string3 = USTR("[#Command]");
		Assert::IsTrue(parser.ReplaceVariables(string3, true));
		Assert::AreEqual(string3.c_str(), USTR("return 'Second'"));

		UString string4 = USTR("[#*Var[#Index]*]");
		Assert::IsTrue(parser.ReplaceVariables(string4, true));
		Assert::AreEqual(string4.c_str(), USTR("[#Var2]"));
	}

	TEST_METHOD(TestNestedVariablesWithMeasures)
	{
		ConfigParser parser;
		parser.Initialize(USTR(""));

		parser.SetVariable(USTR("Index"), USTR("2"));
		parser.SetVariable(USTR("Var2"), USTR("Second"));

		TestMeasureString measureString2(USTR("MeasureString2"));
		parser.SetValue(USTR("MeasureString2"), USTR("String"), USTR("Second"));
		measureString2.Read(parser);
		parser.AddSection(&measureString2);

		TestMeasureString measureIndex(USTR("MeasureIndex"));
		parser.SetValue(USTR("MeasureIndex"), USTR("String"), USTR("2"));
		measureIndex.Read(parser);
		parser.AddSection(&measureIndex);

		UString string1 = USTR("[#Var[&MeasureIndex]]");
		Assert::IsTrue(parser.ReplaceMeasures(string1));
		Assert::AreEqual(string1.c_str(), USTR("Second"));

		UString string2 = USTR("[&MeasureString[#Index]]");
		Assert::IsTrue(parser.ReplaceMeasures(string2));
		Assert::AreEqual(string2.c_str(), USTR("Second"));

		UString string3 = USTR("[&MeasureString[&MeasureIndex]]");
		Assert::IsTrue(parser.ReplaceMeasures(string3));
		Assert::AreEqual(string3.c_str(), USTR("Second"));

		UString string4 = USTR("[&MeasureScript:GetWelcome('[&MeasureString[#Index]]')]");
		Assert::IsTrue(parser.ReplaceMeasures(string4));
		Assert::AreEqual(string4.c_str(), USTR("[&MeasureScript:GetWelcome('Second')]"));

		UString string5 = USTR("[MeasureString2] [&MeasureString2] [#Var2]");
		Assert::IsTrue(parser.ReplaceMeasures(string5));
		Assert::AreEqual(string5.c_str(), USTR("Second Second Second"));

		UString string6 = USTR("[*MeasureString2*] [&MeasureString2]");
		Assert::IsTrue(parser.ReplaceMeasures(string6));
		Assert::AreEqual(string6.c_str(), USTR("[MeasureString2] Second"));

		UString string7 = USTR("[MeasureString[#Index]]");
		Assert::IsTrue(parser.ReplaceMeasures(string7));
		Assert::AreEqual(string7.c_str(), USTR("Second"));

		UString string8 = USTR("[MeasureString[MeasureIndex]]");
		Assert::IsTrue(parser.ReplaceMeasures(string8));
		Assert::AreEqual(string8.c_str(), USTR("[MeasureString2]"));
	}

	TEST_METHOD(TestSingleLetterSectionVariables)
	{
		ConfigParser parser;
		parser.Initialize(USTR(""));

		TestMeasureString measure(USTR("M"));
		parser.SetValue(USTR("M"), USTR("String"), USTR("Single"));
		measure.Read(parser);
		parser.AddSection(&measure);

		UString string1 = USTR("[M]");
		Assert::IsTrue(parser.ReplaceMeasures(string1));
		Assert::AreEqual(string1.c_str(), USTR("Single"));

		UString string2 = USTR("[#]");
		Assert::IsFalse(parser.ReplaceVariables(string2, true));
		Assert::AreEqual(string2.c_str(), USTR("[#]"));
	}

	TEST_METHOD(TestMeasureSectionVariableSelectors)
	{
		Skin skin(USTR(""), USTR(""), false);
		ConfigParser& parser = skin.GetParser();
		parser.Initialize(USTR(""), &skin, nullptr);

		TestMeasureString measure(USTR("MeasureString"));
		parser.SetValue(USTR("MeasureString"), USTR("String"), USTR(" !*'();:@test&=+$,/?#[ing]"));
		parser.SetValue(USTR("MeasureString"), USTR("MinValue"), USTR("12"));
		parser.SetValue(USTR("MeasureString"), USTR("MaxValue"), USTR("34"));
		measure.Read(parser);
		parser.AddSection(&measure);

		AssertSectionVariableSelector(parser, USTR("MeasureString"), USTR("MaxValue"), USTR("34"));
		AssertSectionVariableSelector(parser, USTR("MeasureString"), USTR("MinValue"), USTR("12"));
		AssertSectionVariableSelector(parser, USTR("MeasureString"), USTR("EncodeUrl"), USTR("%20%21%2A%27%28%29%3B%3A%40test%26%3D%2B%24%2C%2F%3F%23%5Bing%5D"));
		AssertSectionVariableSelector(parser, USTR("MeasureString"), USTR("EscapeRegExp"), USTR(" !\\*'\\(\\);:@test&=\\+\\$,/\\?#\\[ing]"));
	}

	TEST_METHOD(TestMeasureSectionVariableValueSelectors)
	{
		Skin skin(USTR(""), USTR(""), false);
		ConfigParser& parser = skin.GetParser();
		parser.Initialize(USTR(""), &skin, nullptr);

		TestMeasure measure(&skin, USTR("Measure"));
		parser.SetValue(USTR("Measure"), USTR("MinValue"), USTR("10"));
		parser.SetValue(USTR("Measure"), USTR("MaxValue"), USTR("50"));
		measure.Read(parser);
		measure.SetTestValue(30.0);
		parser.AddSection(&measure);

		AssertSectionVariableSelector(parser, USTR("Measure"), USTR("%"), USTR("50"));
		AssertSectionVariableSelector(parser, USTR("Measure"), USTR("%,1"), USTR("50.0"));
		AssertSectionVariableSelector(parser, USTR("Measure"), USTR(""), USTR("30"));
		AssertSectionVariableSelector(parser, USTR("Measure"), USTR("2"), USTR("30.00"));
		AssertSectionVariableSelector(parser, USTR("Measure"), USTR("/5"), USTR("6"));
		AssertSectionVariableSelector(parser, USTR("Measure"), USTR("/5, 2"), USTR("6.00"));
		AssertSectionVariableSelector(parser, USTR("Measure"), USTR("MaxValue:/5"), USTR("10"));
		AssertSectionVariableSelector(parser, USTR("Measure"), USTR("MaxValue:/5, 2"), USTR("10.00"));
		AssertInvalidSectionVariableSelector(parser, USTR("Measure"), USTR("MaxValue:%"));
		AssertInvalidSectionVariableSelector(parser, USTR("Measure"), USTR("/0"));

		TestMeasure colonMeasure(&skin, USTR("Measure:Colon"));
		parser.SetValue(USTR("Measure:Colon"), USTR("MinValue"), USTR("10"));
		parser.SetValue(USTR("Measure:Colon"), USTR("MaxValue"), USTR("50"));
		colonMeasure.Read(parser);
		colonMeasure.SetTestValue(30.0);
		parser.AddSection(&colonMeasure);

		AssertSectionVariableSelector(parser, USTR("Measure:Colon"), USTR("/5"), USTR("6"));
	}

	TEST_METHOD(TestMeterSectionVariableSelectors)
	{
		Skin skin(USTR(""), USTR(""), false);
		ConfigParser& parser = skin.GetParser();
		parser.Initialize(USTR(""), &skin, nullptr);

		auto* meter = new TestMeter(&skin, USTR("Meter"));
		meter->SetBounds(10, 20, 30, 40);
		AddMeterToSkinForTests(skin, meter);

		AssertSectionVariableSelector(parser, USTR("Meter"), USTR("X"), USTR("10"));
		AssertSectionVariableSelector(parser, USTR("Meter"), USTR("Y"), USTR("20"));
		AssertSectionVariableSelector(parser, USTR("Meter"), USTR("W"), USTR("30"));
		AssertSectionVariableSelector(parser, USTR("Meter"), USTR("H"), USTR("40"));
		AssertSectionVariableSelector(parser, USTR("Meter"), USTR("XW"), USTR("40"));
		AssertSectionVariableSelector(parser, USTR("Meter"), USTR("YH"), USTR("60"));
		AssertInvalidSectionVariableSelector(parser, USTR("Meter"), USTR("Invalid"));
	}

	TEST_METHOD(TestRelativeYToBoundsUsesAlignedBottom)
	{
		Skin skin(L"", L"", false);
		ConfigParser& parser = skin.GetParser();
		parser.Initialize(L"", &skin, nullptr);

		auto* text = new MeterString(&skin, L"Text");
		auto* follower = new TestMeter(&skin, L"Follower");
		AddMeterToSkinForTests(skin, text);
		AddMeterToSkinForTests(skin, follower);
		follower->SetRelativeMeter(text);

		parser.SetValue(L"Text", L"Y", L"100");
		parser.SetValue(L"Text", L"W", L"100");
		parser.SetValue(L"Text", L"H", L"20");
		parser.SetValue(L"Text", L"ClipString", L"1");
		parser.SetValue(L"Follower", L"Y", L"0R");

		for (const auto& [alignment, bottom] : {
			std::pair{ L"LeftTop", 120 },
			std::pair{ L"LeftCenter", 110 },
			std::pair{ L"LeftBottom", 100 } })
		{
			parser.SetValue(L"Text", L"StringAlign", alignment);
			text->Section::ReadOptions(parser, true);

			parser.SetValue(L"Follower", L"RelativeYToBounds", L"0");
			follower->ReadOptions(parser, true);
			Assert::AreEqual(120, follower->GetY());

			parser.SetValue(L"Follower", L"RelativeYToBounds", L"1");
			follower->ReadOptions(parser, true);
			Assert::AreEqual(bottom, text->GetY() + text->GetH());
			Assert::AreEqual(bottom, follower->GetY());
		}

		parser.SetValue(L"Follower", L"Y", L"7R");
		follower->ReadOptions(parser, true);
		Assert::AreEqual(107, follower->GetY());

		parser.SetValue(L"Follower", L"Y", L"7r");
		follower->ReadOptions(parser, true);
		Assert::AreEqual(107, follower->GetY());

		parser.SetValue(L"Follower", L"Y", L"7");
		follower->ReadOptions(parser, true);
		Assert::AreEqual(7, follower->GetY());
	}

	TEST_METHOD(TestNestedVariableChain)
	{
		ConfigParser parser;
		parser.Initialize(USTR(""));

		parser.SetVariable(USTR("Chain1"), USTR("[#Chain2]"));
		parser.SetVariable(USTR("Chain2"), USTR("[#Chain3]"));
		parser.SetVariable(USTR("Chain3"), USTR("Final"));
		UString string1 = USTR("[#Chain1]");
		Assert::IsTrue(parser.ReplaceVariables(string1, true));
		Assert::AreEqual(string1.c_str(), USTR("Final"));

		parser.SetVariable(USTR("Deep1"), USTR("[#Deep2]"));
		parser.SetVariable(USTR("Deep2"), USTR("[#Deep3]"));
		parser.SetVariable(USTR("Deep3"), USTR("[#Deep4]"));
		parser.SetVariable(USTR("Deep4"), USTR("[#Deep5]"));
		parser.SetVariable(USTR("Deep5"), USTR("[#Deep6]"));
		parser.SetVariable(USTR("Deep6"), USTR("[#Deep7]"));
		parser.SetVariable(USTR("Deep7"), USTR("[#Deep8]"));
		parser.SetVariable(USTR("Deep8"), USTR("[#Deep9]"));
		parser.SetVariable(USTR("Deep9"), USTR("[#Deep10]"));
		parser.SetVariable(USTR("Deep10"), USTR("[#Deep11]"));
		parser.SetVariable(USTR("Deep11"), USTR("[#Deep12]"));
		parser.SetVariable(USTR("Deep12"), USTR("[#Deep13]"));
		parser.SetVariable(USTR("Deep13"), USTR("Done"));

		UString string2 = USTR("[#Deep1]");
		Assert::IsTrue(parser.ReplaceVariables(string2, true));
		Assert::AreEqual(string2.c_str(), USTR("[#Deep12]"));
	}

	TEST_METHOD(TestSelfReferencingNestedVariable)
	{
		ConfigParser parser;
		parser.Initialize(USTR(""));

		parser.SetVariable(USTR("SelfRef"), USTR("[#SelfRef]"));
		UString string1 = USTR("[#SelfRef]");
		Assert::IsTrue(parser.ReplaceVariables(string1, true));
		Assert::AreEqual(string1.c_str(), USTR("[#SelfRef]"));
	}

	TEST_METHOD(TestCharacterReferences)
	{
		ConfigParser parser;
		parser.Initialize(USTR(""));

		UString string1 = USTR("[\\65][\\x42][\\X43]");
		Assert::IsTrue(parser.ReplaceVariables(string1, true));
		Assert::AreEqual(string1.c_str(), USTR("ABC"));

		UString string2 = USTR("[&MeasureScript:Escape('[\\39]quoted[\\39]')]");
		Assert::IsTrue(parser.ReplaceMeasures(string2));
		Assert::AreEqual(string2.c_str(), USTR("[&MeasureScript:Escape(''quoted'')]"));

		UString string3 = USTR("[\\0][\\x][\\x110000][\\NotANumber]");
		Assert::IsFalse(parser.ReplaceVariables(string3, true));
		Assert::AreEqual(string3.c_str(), USTR("[\\0][\\x][\\x110000][\\NotANumber]"));

		UString string4 = USTR("[\\*65*]");
		Assert::IsFalse(parser.ReplaceVariables(string4, true));
		Assert::AreEqual(string4.c_str(), USTR("[\\65]"));
	}

	TEST_METHOD(TestBracketHeavyNonVariableStrings)
	{
		ConfigParser parser;
		parser.Initialize(USTR(""));

		auto makeRegExp = [](size_t count) -> UString
		{
			UString result;
			result.reserve(count * 10);
			for (size_t i = 0; i < count; ++i)
			{
				result += USTR("(?:[A-Z])");
			}
			return result;
		};

		UString string1 = makeRegExp(999);
		const UString expected1 = string1;
		Assert::IsFalse(parser.ReplaceMeasures(string1));
		Assert::AreEqual(string1.c_str(), expected1.c_str());

		UString string2 = makeRegExp(1000);
		const UString expected2 = string2;
		Assert::IsFalse(parser.ReplaceMeasures(string2));
		Assert::AreEqual(string2.c_str(), expected2.c_str());
	}
};
