// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Measure.h"
#include "../Common/UnitTest.h"

class SubstituteTestMeasure : public Measure
{
public:
	SubstituteTestMeasure() : Measure(nullptr, USTR("TestMeasure")) {}

	bool SetSubstitute(UStringView value, bool regexp = false)
	{
		m_Substitute.clear();
		m_RegExpSubstitute = regexp;
		return ParseSubstitute(value);
	}

	UString ApplySubstitute(UStringView value)
	{
		return UString(CheckSubstitute(value));
	}

	UINT GetTypeID() override { return TypeID<SubstituteTestMeasure>(); }

protected:
	void UpdateValue() override {}
};

TEST_CLASS(Library_Measure_Test)
{
public:
	TEST_METHOD(TestPlainSubstitute)
	{
		SubstituteTestMeasure measure;
		Assert::IsTrue(measure.SetSubstitute(USTR("first\":\"1\",\"second\":\"2")));
		Assert::AreEqual(USTR("1 2"), measure.ApplySubstitute(USTR("first second")).c_str());
	}

	TEST_METHOD(TestEmptyPatternSubstitute)
	{
		SubstituteTestMeasure measure;
		Assert::IsTrue(measure.SetSubstitute(USTR("\":\"N/A")));
		Assert::AreEqual(USTR("N/A"), measure.ApplySubstitute(USTR("")).c_str());
	}

	TEST_METHOD(TestQuotedDelimiters)
	{
		SubstituteTestMeasure measure;
		Assert::IsTrue(measure.SetSubstitute(USTR("a,b\":\"c:d")));
		Assert::AreEqual(USTR("c:d"), measure.ApplySubstitute(USTR("a,b")).c_str());
	}

	TEST_METHOD(TestMixedQuotes)
	{
		SubstituteTestMeasure measure;
		Assert::IsTrue(measure.SetSubstitute(USTR("\"first\":'second'")));
		Assert::AreEqual(USTR("second"), measure.ApplySubstitute(USTR("first")).c_str());
	}

	TEST_METHOD(TestRegexpSubstituteCanBeReused)
	{
		SubstituteTestMeasure measure;
		Assert::IsTrue(measure.SetSubstitute(USTR(R"regexp((\d+)":"<\1>)regexp"), true));
		Assert::AreEqual(USTR("a<12>b"), measure.ApplySubstitute(USTR("a12b")).c_str());
		Assert::AreEqual(USTR("c<34>d"), measure.ApplySubstitute(USTR("c34d")).c_str());
	}

	TEST_METHOD(TestQuotedPairSeparator)
	{
		SubstituteTestMeasure measure;
		Assert::IsTrue(measure.SetSubstitute(USTR(R"(a"":""","b":"c)"), true));
		Assert::AreEqual(USTR("c"), measure.ApplySubstitute(USTR("ab")).c_str());
	}

	TEST_METHOD(TestTrailingWhitespaceReplacement)
	{
		SubstituteTestMeasure measure;
		Assert::IsTrue(measure.SetSubstitute(USTR("a\":\"  "), true));
		Assert::AreEqual(USTR("  "), measure.ApplySubstitute(USTR("a")).c_str());
	}

	TEST_METHOD(TestInvalidRegexpUsesPlainSubstitute)
	{
		SubstituteTestMeasure measure;
		Assert::IsTrue(measure.SetSubstitute(USTR("[\":\"x"), true));
		Assert::AreEqual(USTR("axbx"), measure.ApplySubstitute(USTR("a[b[")).c_str());
	}

	TEST_METHOD(TestInvalidSubstitute)
	{
		SubstituteTestMeasure measure;
		Assert::IsFalse(measure.SetSubstitute(USTR("first\":\"1\",\"broken")));
	}
};
