// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "MathParser.h"
#include "UnitTest.h"

#include "String.h"

TEST_CLASS(Common_MathParser_Test)
{
public:
	void ParseAssert(double expected, const WCHAR* formula)
	{
		MathParser mathParser;
		double value = 0.0;
		Assert::IsNull(mathParser.Parse(formula, &value));
		Assert::AreEqual(expected, value);
	}

	TEST_METHOD(TestParse)
	{
		ParseAssert(5.0, USTR("5"));
		ParseAssert(5.0, USTR("      5      "));
		ParseAssert(5.0, USTR("((((5))))"));
		ParseAssert(10.0, USTR("(5 + 5)"));
		ParseAssert(-10.0, USTR("(-5 - 5)"));
		ParseAssert(10.0, USTR("-(-5-5)"));
		ParseAssert(10.0, USTR("-(-5+-5)"));
		ParseAssert(1.0, USTR("1 && 1"));
		ParseAssert(0.0, USTR("1 && 0"));
		ParseAssert(1.0, USTR("1 || 1"));
		ParseAssert(1.0, USTR("1 || -1"));
		ParseAssert(0.0, USTR("1 < 2 && 2 > 1"));
		ParseAssert(1.0, USTR("(1 < 2) && (2 > 1)"));
		ParseAssert(sin(50.0), USTR("sin(50)"));
		ParseAssert(-sin(100.0), USTR("-sin((25 + 25) * 2)"));
		ParseAssert(1.0, USTR("01"));
		ParseAssert(11.0, USTR("011"));
		ParseAssert(3.0, USTR("0b11"));
		ParseAssert(10.0, USTR("0xA"));
		ParseAssert(10.0, USTR("0o12"));
		ParseAssert(2.0, USTR("1 ? 2 : 3"));
		ParseAssert(3.0, USTR("0 ? 2 : 3"));
		ParseAssert(5.0, USTR("1 ? (2 + 3) : 3"));
		ParseAssert(2.0, USTR("1 ? 2 : 3"));
		ParseAssert(4.0, USTR("1 ? 2 : 0 ? 4 : 5"));
		ParseAssert(4.0, USTR("1 ? 2 : 1 ? 4 : 5"));
		ParseAssert(2.0, USTR("1 ? 2 : (1 ? 4 : 5)"));
		ParseAssert(5.0, USTR("0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:(0?1:5)))))))))))))))))))))))))))))"));
		ParseAssert(1.0, USTR("trunc(1.5)"));
		ParseAssert(-1.0, USTR("trunc(-1.5)"));
		ParseAssert(2.0, USTR("round(1.555)"));
		ParseAssert(1.56, USTR("round(1.555, 2)"));
		ParseAssert(-2.0, USTR("min(1, -2)"));
		ParseAssert(3.0, USTR("max(3, -2)"));
		ParseAssert(3.0, USTR("clamp(6, -2, 3)"));

		MathParser mathParser;
		MathParser mathParserWithValueHelper(GetValueHelper);
		MathParser mathParserWithContext(GetValueHelper, (void*)1);
		double value;

		Assert::IsNotNull(mathParser.Parse(USTR("1 ? 0 ? 4 : 5 : 3"), &value));
		Assert::IsNotNull(mathParser.Parse(USTR("++1"), &value));
		Assert::IsNotNull(mathParser.Parse(USTR("((1)"), &value));
		Assert::IsNotNull(mathParser.Parse(USTR("1 / 0"), &value));
		Assert::IsNotNull(mathParser.Parse(USTR("1 &&"), &value));
		Assert::IsNotNull(mathParser.Parse(USTR("a"), &value));

		Assert::IsNull(mathParser.Parse(USTR("e"), &value));
		Assert::AreEqual(2, (int)value);

		Assert::IsNull(mathParser.Parse(USTR("pi"), &value));
		Assert::AreEqual(3, (int)value);

		Assert::IsNull(mathParserWithValueHelper.Parse(USTR("pi"), &value));
		Assert::AreEqual(3, (int)value);

		Assert::IsNull(mathParserWithValueHelper.Parse(USTR("a + 5"), &value));
		Assert::AreEqual(15.0, value);

		Assert::IsNull(mathParserWithValueHelper.Parse(USTR("bbb"), &value));
		Assert::AreEqual(20.0, value);

		Assert::IsNull(mathParserWithContext.Parse(USTR("(ccc_)"), &value));
		Assert::AreEqual(30.0, value);

		Assert::IsNull(mathParserWithValueHelper.CheckedParse(USTR("a + 5"), &value));
		Assert::AreEqual(15.0, value);

		Assert::IsNull(mathParserWithContext.CheckedParse(USTR("(ccc_)"), &value));
		Assert::AreEqual(30.0, value);
	}

	TEST_METHOD(TestParseToMatchingClosingBracket)
	{
		MathParser mathParser;
		double value = 0.0;
		const WCHAR* parseEnd = nullptr;
		const WCHAR* formula = USTR("(1 + min(2, 3))tail");

		Assert::IsNull(mathParser.Parse(
			formula, &value, MathParser::ParseMode::MatchingClosingBracket, &parseEnd));
		Assert::AreEqual(3.0, value);
		Assert::AreEqual(USTR("tail"), parseEnd);
	}

	TEST_METHOD(TestParseWithWStringView)
	{
		MathParser mathParser;
		double value = 0.0;

		// The view ends mid-buffer; parsing must stop there even though the underlying
		// buffer isn't null-terminated at that point and keeps going with more digits.
		const UString buffer(USTR("123456"));
		const UStringView formula(buffer.data(), 3);
		Assert::IsNull(mathParser.Parse(formula, &value));
		Assert::AreEqual(123.0, value);

		// Same, but where the boundary falls inside a decimal number: the view must be
		// parsed as "3.1", not "3.123456", even though wcstod would read straight through
		// the boundary if not for the bounded re-parse.
		const UString decimalBuffer(USTR("3.123456"));
		const UStringView decimalFormula(decimalBuffer.data(), 3);
		Assert::IsNull(mathParser.Parse(decimalFormula, &value));
		Assert::AreEqual(3.1, value);

		// A UStringView can be parsed directly, without first copying it into a
		// null-terminated UString.
		const UString parenBuffer(USTR("(1 + 2)"));
		const UStringView parenFormula(parenBuffer.data(), parenBuffer.size());
		const WCHAR* parseEnd = nullptr;
		Assert::IsNull(mathParser.Parse(
			parenFormula, &value, MathParser::ParseMode::MatchingClosingBracket, &parseEnd));
		Assert::AreEqual(3.0, value);
		Assert::AreEqual(USTR(""), parseEnd);
	}

	static bool GetValueHelper(const WCHAR* str, int len, double* value, void* context)
	{
		if (wcsncmp(str, USTR("a"), len) == 0)
		{
			*value = 10.0;
			return true;
		}
		else if (wcsncmp(str, USTR("bbb"), len) == 0)
		{
			*value = 20.0;
			return true;
		}
		else if (wcsncmp(str, USTR("ccc_"), len) == 0 && context == (void*)1)
		{
			*value = 30.0;
			return true;
		}
		else if (wcsncmp(str, USTR("pi"), len) == 0)
		{
			*value = 40.0;
			return true;
		}

		return false;
	}
};
