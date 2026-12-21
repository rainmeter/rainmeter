// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "CommandHandler.h"
#include "ConfigParser.h"
#include "Measure.h"
#include "Meter.h"
#include "Skin.h"
#include "../Common/UnitTest.h"

class BangTestMeasure : public Measure
{
public:
	BangTestMeasure(Skin* skin) : Measure(skin, USTR("BangTestMeasure")) {}
	UINT GetTypeID() override { return TypeID<BangTestMeasure>(); }

	void SetValues(int integer, double number, BangInteger relativeInteger, BangNumber relativeNumber, const WCHAR* text)
	{
		++calls;
		Assert::AreEqual(5, integer);
		Assert::AreEqual(-2.5, number);
		Assert::AreEqual(-3, relativeInteger.value);
		Assert::IsTrue(relativeInteger.relative);
		Assert::AreEqual(1.5, relativeNumber.value);
		Assert::IsTrue(relativeNumber.relative);
		Assert::AreEqual(USTR("(unparsed text)"), text);
	}

	void Run() { ++calls; }
	int calls = 0;

protected:
	void UpdateValue() override {}
};

class BangTestMeter : public Meter
{
public:
	BangTestMeter(Skin* skin) : Meter(skin, USTR("BangTestMeter")) {}
	UINT GetTypeID() override { return TypeID<BangTestMeter>(); }

	void SetValues(int index, int length)
	{
		++calls;
		Assert::AreEqual(3, index);
		Assert::AreEqual(-1, length);
	}

	int calls = 0;
};

TEST_CLASS(Library_CommandHandler_Test)
{
public:
	TEST_METHOD(TestSkinPrefixCase)
	{
		CommandHandler handler;
		for (const auto* bang : { USTR("Skin:Move"), USTR("skin:move"), USTR("SKIN:MOVE"), USTR("sKiN:Move") })
		{
			std::vector<UString> args = { USTR("Group=BangTest"), USTR("10"), USTR("20") };
			handler.ExecuteBang(bang, args, nullptr);
			// Target-first dispatch consumes only the selector, even with no matching skins.
			Assert::IsTrue(args == std::vector<UString>{ USTR("10"), USTR("20") });
		}
	}

	TEST_METHOD(TestGroupSelectorCase)
	{
		for (UStringView selector : { USTR("Group=A|b"), USTR("group=A|b"), USTR("GROUP=A|b"), USTR("gRoUp=A|b") })
		{
			Assert::IsTrue(ConsumeGroupSelector(selector));
			Assert::IsTrue(selector == USTR("A|b"));
		}

		for (UStringView selector : { USTR("Gro"), USTR("Group"), USTR("Group =A"), USTR("Groups=A"), USTR("MyGroup=A") })
		{
			const auto original = selector;
			Assert::IsFalse(ConsumeGroupSelector(selector));
			Assert::IsTrue(selector == original);
		}
	}

	TEST_METHOD(TestTypedMeasureRegistration)
	{
		Skin skin(USTR(""), USTR(""), false);
		skin.GetParser().Initialize(USTR(""), &skin, nullptr);
		BangTestMeasure measure(&skin);
		CurrentSectionScope currentSection(&skin, &measure);
		CommandHandler::RegisterMeasureBang<BangTestMeasure, &BangTestMeasure::SetValues>(measure.GetTypeID(), USTR("BangTest:Values"));
		CommandHandler::RegisterMeasureBang<BangTestMeasure, &BangTestMeasure::Run>(measure.GetTypeID(), USTR("BangTest:Run"));
		CommandHandler handler;

		std::vector<UString> args = { USTR("(2 + 3)"), USTR("-2.5"), USTR("-(7 / 2)"), USTR("+(3 / 2)"), USTR("(unparsed text)") };
		handler.ExecuteBang(USTR("BangTest:Values"), args, &skin);
		Assert::AreEqual(1, measure.calls);

		args[1] = USTR("invalid");
		handler.ExecuteBang(USTR("BangTest:Values"), args, &skin);
		Assert::AreEqual(1, measure.calls);

		args.pop_back();
		handler.ExecuteBang(USTR("BangTest:Values"), args, &skin);
		Assert::AreEqual(1, measure.calls);

		args.clear();
		handler.ExecuteBang(USTR("BangTest:Run"), args, &skin);
		Assert::AreEqual(2, measure.calls);
	}

	TEST_METHOD(TestTypedMeterRegistration)
	{
		Skin skin(USTR(""), USTR(""), false);
		skin.GetParser().Initialize(USTR(""), &skin, nullptr);
		BangTestMeter meter(&skin);
		CurrentSectionScope currentSection(&skin, &meter);
		CommandHandler::RegisterMeterBang<BangTestMeter, &BangTestMeter::SetValues>(meter.GetTypeID(), USTR("BangTest:Select"));
		CommandHandler handler;
		std::vector<UString> args = { USTR("(6 / 2)"), USTR("-1") };
		handler.ExecuteBang(USTR("BangTest:Select"), args, &skin);
		Assert::AreEqual(1, meter.calls);

		args[1] = USTR("2147483648");
		handler.ExecuteBang(USTR("BangTest:Select"), args, &skin);
		Assert::AreEqual(1, meter.calls);
	}

	TEST_METHOD(TestNumbersAndFormulas)
	{
		ConfigParser parser;
		const auto literal = CommandHandler::ParseBangNumber(parser, USTR(" 12.5 "));
		Assert::IsTrue(literal.has_value());
		Assert::AreEqual(12.5, literal->value);
		Assert::IsFalse(literal->relative);

		const auto formula = CommandHandler::ParseBangNumber(parser, USTR(" (2 + 3) * 2 "));
		Assert::IsFalse(formula.has_value());
		const auto nested = CommandHandler::ParseBangNumber(parser, USTR(" ((2 + 3) * 2) "));
		Assert::IsTrue(nested.has_value());
		Assert::AreEqual(10.0, nested->value);

		const UString bounded = USTR("(2 + 3)tail");
		const auto value = CommandHandler::ParseBangNumber(parser, UStringView(bounded).substr(0, 7));
		Assert::IsTrue(value.has_value());
		Assert::AreEqual(5.0, value->value);
	}

	TEST_METHOD(TestRelativeMode)
	{
		ConfigParser parser;
		const auto positive = CommandHandler::ParseBangNumber(parser, USTR(" +(2 + 3) "), true);
		Assert::IsTrue(positive.has_value());
		Assert::AreEqual(5.0, positive->value);
		Assert::IsTrue(positive->relative);

		const auto negative = CommandHandler::ParseBangNumber(parser, USTR("-(2 + 3)"), true);
		Assert::IsTrue(negative.has_value());
		Assert::AreEqual(-5.0, negative->value);
		Assert::IsTrue(negative->relative);

		const auto absolute = CommandHandler::ParseBangNumber(parser, USTR("(-5)"), true);
		Assert::IsTrue(absolute.has_value());
		Assert::AreEqual(-5.0, absolute->value);
		Assert::IsFalse(absolute->relative);

		const auto coordinate = CommandHandler::ParseBangNumber(parser, USTR("-5"));
		Assert::IsTrue(coordinate.has_value());
		Assert::AreEqual(-5.0, coordinate->value);
		Assert::IsFalse(coordinate->relative);
	}

	TEST_METHOD(TestInvalidNumbers)
	{
		ConfigParser parser;
		const WCHAR* invalid[] = { USTR(""), USTR(" "), USTR("+"), USTR("--1"), USTR("+-1"), USTR("12tail"), USTR("(2 +)"), USTR("(2 + 3)tail"), USTR("1e9999"), USTR("nan"), USTR("inf") };
		for (const WCHAR* argument : invalid)
		{
			Assert::IsFalse(CommandHandler::ParseBangNumber(parser, argument, true).has_value());
		}
	}

	TEST_METHOD(TestIntegerConversion)
	{
		ConfigParser parser;
		const auto fraction = CommandHandler::ParseBangInteger(parser, USTR("-(7 / 2)"), true);
		Assert::IsTrue(fraction.has_value());
		Assert::AreEqual(-3, fraction->value);
		Assert::IsTrue(fraction->relative);

		Assert::IsTrue(CommandHandler::ParseBangInteger(parser, USTR("2147483647")).has_value());
		Assert::IsTrue(CommandHandler::ParseBangInteger(parser, USTR("-2147483648")).has_value());
		Assert::IsFalse(CommandHandler::ParseBangInteger(parser, USTR("2147483648")).has_value());
		Assert::IsFalse(CommandHandler::ParseBangInteger(parser, USTR("(-2147483649)")).has_value());
		Assert::IsFalse(CommandHandler::ParseBangInteger(parser, USTR("(2147483647 + 1)")).has_value());
	}
};
