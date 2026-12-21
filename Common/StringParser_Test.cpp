// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "String.h"
#include "StringParser.h"
#include "MathParser.h"
#include "UnitTest.h"

TEST_CLASS(Common_StringParser_Test)
{
public:
	TEST_METHOD(TestConsumeString)
	{
		StringParser parser(USTR("PrefixSuffix"));

		Assert::IsTrue(parser.Consume(USTR("Prefix")));
		Assert::IsFalse(parser.IsConsumed());
		Assert::IsTrue(parser.ConsumeRest(USTR("Suffix")));
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeRestStringRollback)
	{
		StringParser parser(USTR("PrefixSuffix"));

		Assert::IsFalse(parser.ConsumeRest(USTR("Prefix")));
		Assert::IsTrue(parser.ConsumeRest(USTR("PrefixSuffix")));
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeChar)
	{
		StringParser parser(USTR("xY"));

		Assert::IsTrue(parser.Consume(USTR('X')));
		Assert::IsTrue(parser.ConsumeRest(USTR('y')));
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeStringMatchCaseOption)
	{
		StringParser parser(USTR("Prefix"));

		Assert::IsFalse(parser.Consume(USTR("prefix"), StringParser::MatchCase));
		Assert::IsTrue(parser.Consume(USTR("Prefix"), StringParser::MatchCase));
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeWhitespace)
	{
		StringParser parser(USTR(" \t\r\nValue"));

		parser.ConsumeWhitespace();
		Assert::IsTrue(parser.ConsumeRest(USTR("Value")));
	}

	TEST_METHOD(TestConsumeInt)
	{
		StringParser parser(USTR("-123rest"));

		const auto value = parser.ConsumeInt();
		Assert::IsTrue(value.has_value());
		Assert::AreEqual(-123, *value);
		Assert::IsTrue(parser.ConsumeRest(USTR("rest")));
	}

	TEST_METHOD(TestConsumeUInt)
	{
		StringParser parser(USTR("42tail"));

		const auto value = parser.ConsumeUInt();
		Assert::IsTrue(value.has_value());
		Assert::AreEqual((UINT)42, *value);
		Assert::IsTrue(parser.ConsumeRest(USTR("tail")));
	}

	TEST_METHOD(TestConsumeDouble)
	{
		StringParser parser(USTR("-12.5tail"));

		const auto value = parser.ConsumeDouble();
		Assert::IsTrue(value.has_value());
		Assert::AreEqual(-12.5, *value, 0.0001);
		Assert::IsTrue(parser.ConsumeRest(USTR("tail")));
	}

	TEST_METHOD(TestConsumeNumbersRejectLeadingWhitespaceByDefault)
	{
		StringParser parser(USTR(" 42"));

		Assert::IsFalse(parser.ConsumeInt().has_value());
		Assert::IsFalse(parser.IsConsumed());
		Assert::IsTrue(parser.ConsumeRest(USTR(" 42")));
	}

	TEST_METHOD(TestConsumeNumbersSkipWhitespaceOption)
	{
		StringParser parser(USTR(" \t42\r\n"));

		const auto value = parser.ConsumeRestInt(StringParser::SkipWhitespace);
		Assert::IsTrue(value.has_value());
		Assert::AreEqual(42, *value);
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeStringSkipWhitespaceOption)
	{
		StringParser parser(USTR(" \tValue\r\n"));

		Assert::IsTrue(parser.ConsumeRest(USTR("Value"), StringParser::SkipWhitespace));
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeRestNumberRollback)
	{
		StringParser parser(USTR("42tail"));

		Assert::IsFalse(parser.ConsumeRestInt().has_value());
		Assert::IsTrue(parser.ConsumeRest(USTR("42tail")));
	}

	TEST_METHOD(TestConsumeIntOrFormula)
	{
		MathParser mathParser;
		StringParser parser(USTR("(1 + min(2, 3))tail"));

		const auto value = parser.ConsumeIntOrFormula(mathParser);
		Assert::IsTrue(value.has_value());
		Assert::AreEqual(3, *value);
		Assert::IsTrue(parser.ConsumeRest(USTR("tail")));
	}

	TEST_METHOD(TestConsumeRestDoubleOrFormulaSkipWhitespace)
	{
		MathParser mathParser;
		StringParser parser(USTR(" \t(5 / 2)\r\n"));

		const auto value = parser.ConsumeRestDoubleOrFormula(mathParser, StringParser::SkipWhitespace);
		Assert::IsTrue(value.has_value());
		Assert::AreEqual(2.5, *value, 0.0001);
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeRestFormulaRollback)
	{
		MathParser mathParser;
		StringParser parser(USTR("(1 + 2)tail"));

		Assert::IsFalse(parser.ConsumeRestIntOrFormula(mathParser).has_value());
		Assert::IsTrue(parser.ConsumeRest(USTR("(1 + 2)tail")));
	}

	TEST_METHOD(TestConsumeUntil)
	{
		StringParser parser(USTR("first|second|third"));

		AssertValue(USTR("first"), parser.ConsumeUntil(USTR('|')));
		AssertValue(USTR("second"), parser.ConsumeUntil(USTR('|')));
		AssertValue(USTR(""), parser.ConsumeUntil(USTR('|')));
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeUntilSkipWhitespaceOption)
	{
		StringParser parser(USTR("  first \t| second"));

		AssertValue(USTR("first"), parser.ConsumeUntil(USTR('|'), StringParser::SkipWhitespace));
		Assert::IsTrue(parser.ConsumeRest(USTR("second"), StringParser::SkipWhitespace));
	}

	TEST_METHOD(TestConsumeUntilIgnoresParenthesesByDefault)
	{
		StringParser parser(USTR("(1,2),3"));

		AssertValue(USTR("(1"), parser.ConsumeUntil(USTR(',')));
		Assert::IsTrue(parser.ConsumeRest(USTR("2),3")));
	}

	TEST_METHOD(TestConsumeUntilSkipNestedParenthesesOption)
	{
		StringParser parser(USTR("(min(1,2)),3"));

		AssertValue(USTR("(min(1,2))"), parser.ConsumeUntil(USTR(','), StringParser::SkipNestedParentheses));
		Assert::IsTrue(parser.ConsumeRest(USTR("3")));
	}

	TEST_METHOD(TestConsumeUntilIgnoresQuotesByDefault)
	{
		StringParser parser(USTR("'1,2',3"));

		AssertValue(USTR("'1"), parser.ConsumeUntil(USTR(',')));
		Assert::IsTrue(parser.ConsumeRest(USTR("2',3")));
	}

	TEST_METHOD(TestConsumeUntilSkipQuotedOption)
	{
		StringParser parser(USTR("\"1,'2\",'3,\"4',5"));

		AssertValue(USTR("\"1,'2\""), parser.ConsumeUntil(USTR(','), StringParser::SkipQuoted));
		AssertValue(USTR("'3,\"4'"), parser.ConsumeUntil(USTR(','), StringParser::SkipQuoted));
		Assert::IsTrue(parser.ConsumeRest(USTR("5")));
	}

	TEST_METHOD(TestConsumeUntilSkipQuotedOptionUnterminatedQuote)
	{
		StringParser parser(USTR("\"1,2"));

		AssertValue(USTR(""), parser.ConsumeUntil(USTR(','), StringParser::SkipQuoted));
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeUntilCombinedOptions)
	{
		StringParser parser(USTR(" (1 + 2) , tail"));
		const auto option = StringParser::SkipWhitespace | StringParser::SkipNestedParentheses;

		AssertValue(USTR("(1 + 2)"), parser.ConsumeUntil(USTR(','), option));
		Assert::IsTrue(parser.ConsumeRest(USTR("tail"), StringParser::SkipWhitespace));
	}

	TEST_METHOD(TestConsumeUntilLastBeforeStop)
	{
		StringParser parser(USTR("Section:Function('a:b')"));

		AssertValue(USTR("Section"), parser.ConsumeUntilLast(USTR(':'), USTR('(')));
		Assert::IsTrue(parser.ConsumeRest(USTR("Function('a:b')")));
	}

	TEST_METHOD(TestConsumeUntilLastWithoutStop)
	{
		StringParser parser(USTR("Section:MaxValue:/5"));

		AssertValue(USTR("Section:MaxValue"), parser.ConsumeUntilLast(USTR(':'), USTR('(')));
		Assert::IsTrue(parser.ConsumeRest(USTR("/5")));
	}

	TEST_METHOD(TestConsumeUntilLastNoMatch)
	{
		StringParser parser(USTR("Value"));

		AssertValue(USTR(""), parser.ConsumeUntilLast(USTR(':'), USTR('(')));
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeUntilOrRest)
	{
		StringParser parser(USTR("first|second|third"));

		AssertValue(USTR("first"), parser.ConsumeUntilOrRest(USTR('|')));
		AssertValue(USTR("second"), parser.ConsumeUntilOrRest(USTR('|')));
		AssertValue(USTR("third"), parser.ConsumeUntilOrRest(USTR('|')));
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeUntilOrRestTrailingDelimiter)
	{
		StringParser parser(USTR("value|"));

		AssertValue(USTR("value"), parser.ConsumeUntilOrRest(USTR('|')));
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeUntilOrRestEmptyValues)
	{
		StringParser parser(USTR("|first||"));

		AssertValue(USTR(""), parser.ConsumeUntilOrRest(USTR('|')));
		AssertValue(USTR("first"), parser.ConsumeUntilOrRest(USTR('|')));
		AssertValue(USTR(""), parser.ConsumeUntilOrRest(USTR('|')));
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeUntilOrRestOptions)
	{
		StringParser parser(USTR(" (min(1,2)) , tail "));
		const auto option = StringParser::SkipWhitespace | StringParser::SkipNestedParentheses;

		AssertValue(USTR("(min(1,2))"), parser.ConsumeUntilOrRest(USTR(','), option));
		AssertValue(USTR("tail"), parser.ConsumeUntilOrRest(USTR(','), option));
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeHexByte)
	{
		StringParser parser(USTR("0aFFz"));

		AssertHexByte(0x0a, parser.ConsumeHexByte());
		AssertHexByte(0xFF, parser.ConsumeHexByte());
		Assert::IsFalse(parser.ConsumeHexByte().has_value());
		Assert::IsTrue(parser.ConsumeRest(USTR("z")));
	}

	TEST_METHOD(TestConsumeHexByteSingleDigit)
	{
		StringParser parser(USTR("7"));

		AssertHexByte(0x7, parser.ConsumeHexByte());
		Assert::IsTrue(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeHexByteSkipWhitespaceOption)
	{
		StringParser parser(USTR(" 1f"));

		Assert::IsFalse(parser.ConsumeHexByte().has_value());
		AssertHexByte(0x1f, parser.ConsumeHexByte(StringParser::SkipWhitespace));
	}

	TEST_METHOD(TestRemaining)
	{
		StringParser parser(USTR("Prefix|Suffix"));

		AssertValue(USTR("Prefix|Suffix"), parser.Remaining());
		AssertValue(USTR("Prefix"), parser.ConsumeUntilOrRest(USTR('|')));
		AssertValue(USTR("Suffix"), parser.Remaining());
		Assert::IsFalse(parser.IsConsumed());
	}

	TEST_METHOD(TestConsumeSuffixFromLast)
	{
		StringParser parser(USTR("Function(Arg1, F(Arg2)),4"));

		AssertValue(USTR("Function"), parser.ConsumeUntil(USTR('(')));
		Assert::IsTrue(parser.ConsumeSuffixFromLast(USTR(')')));
		AssertValue(USTR("Arg1, F(Arg2)"), parser.Remaining());
	}

	TEST_METHOD(TestConsumeSuffixFromLastNoMatch)
	{
		StringParser parser(USTR("Value"));

		Assert::IsFalse(parser.ConsumeSuffixFromLast(USTR(')')));
		AssertValue(USTR("Value"), parser.Remaining());
	}

private:
	static void AssertValue(const WCHAR* expected, UStringView actual)
	{
		Assert::AreEqual(expected, UString(actual).c_str());
	}

	static void AssertHexByte(UINT expected, std::optional<UINT> actual)
	{
		Assert::IsTrue(actual.has_value());
		Assert::AreEqual(expected, *actual);
	}
};
