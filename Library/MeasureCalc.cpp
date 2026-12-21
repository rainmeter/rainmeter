// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasureCalc.h"
#include "Skin.h"
#include "Logger.h"
#include "../Common/WideString.h"
#include <algorithm>
#include <cerrno>
#include <ctime>
#include <memory>
#include <random>

const int DEFAULT_LOWER_BOUND = 0;
const int DEFAULT_UPPER_BOUND = 100;
const int DEFAULT_UNIQUELIMIT = 65535;

std::mt19937& GetRandomEngine()
{
	static std::unique_ptr<std::mt19937> s_Engine(new std::mt19937((uint32_t)time(nullptr)));
	return *s_Engine;
}

MeasureCalc::MeasureCalc(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_MathParser(GetMeasureValue, this),
	m_ParseError(false),
	m_LowBound(DEFAULT_LOWER_BOUND),
	m_HighBound(DEFAULT_UPPER_BOUND),
	m_UpdateRandom(false),
	m_UniqueRandom(false)
{
}

MeasureCalc::~MeasureCalc()
{
}

void MeasureCalc::UpdateValue()
{
	const WCHAR* errMsg = m_MathParser.Parse(m_Formula.c_str(), &m_Value);
	if (errMsg != nullptr)
	{
		if (!m_ParseError)
		{
			LogErrorF(this, USTR("Calc: %ls"), errMsg);
			m_ParseError = true;
		}
	}
	else
	{
		m_ParseError = false;
	}
}

void MeasureCalc::ReadOptions(ConfigParser::OptionReader& reader)
{
	Measure::ReadOptions(reader);

	// Store the current values so we know if the value needs to be updated
	int oldLowBound = m_LowBound;
	int oldHighBound = m_HighBound;
	bool oldUpdateRandom = m_UpdateRandom;
	bool oldUniqueRandom = m_UniqueRandom;

	UString oldFormula = m_Formula;
	reader.ReadString<"Formula">(m_Formula, USTR(""));

	m_LowBound = reader.ReadInt<"LowBound">(DEFAULT_LOWER_BOUND);
	m_HighBound = reader.ReadInt<"HighBound">(DEFAULT_UPPER_BOUND);
	m_UpdateRandom = reader.ReadBool<"UpdateRandom">(false);
	const size_t range = (m_HighBound - m_LowBound) + 1;

	m_UniqueRandom = (range <= DEFAULT_UNIQUELIMIT) && reader.ReadBool<"UniqueRandom">(false);
	if (!m_UniqueRandom)
	{
		m_UniqueNumbers.clear();
	}

	if (!m_Initialized ||
		wcscmp(m_Formula.c_str(), oldFormula.c_str()) != 0 ||
		oldLowBound != m_LowBound ||
		oldHighBound != m_HighBound ||
		oldUpdateRandom != m_UpdateRandom ||
		oldUniqueRandom != m_UniqueRandom)
	{
		// Reset bounds if |m_LowBound| is greater than |m_HighBound|.
		if (m_LowBound > m_HighBound &&
			(oldLowBound != m_LowBound || oldHighBound != m_HighBound))
		{
			LogErrorF(this, USTR("\"LowBound\" (%i) must be less then or equal to \"HighBound\" (%i)"), m_LowBound, m_HighBound);
		}

		// Reset the list if the bounds are changed
		if (m_UniqueRandom && (
			oldLowBound != m_LowBound ||
			oldHighBound != m_HighBound))
		{
			UpdateUniqueNumberList();
		}

		if (!m_UpdateRandom)
		{
			FormulaReplace();
		}

		const WCHAR* errMsg = m_MathParser.Check(m_Formula.c_str());
		if (errMsg != nullptr)
		{
			LogErrorF(this, USTR("Calc: %ls"), errMsg);
			m_Formula.clear();
		}
	}
}

// This replaces the word Random in the formula with a random number
void MeasureCalc::FormulaReplace()
{
	size_t start = 0, pos;
	do
	{
		pos = m_Formula.find_first_of(USTR("Rr"), start);
		if (pos != UString::npos)
		{
			if (_wcsnicmp(USTR("random"), m_Formula.c_str() + pos, 6) == 0 &&
				(pos == 0 || m_MathParser.IsDelimiter((*(m_Formula.c_str() + pos - 1))) &&
				(pos == (m_Formula.length() - 6) || m_MathParser.IsDelimiter((*(m_Formula.c_str() + pos + 6))))))
			{
				int randNumber = GetRandom();

				const UString number = ToUString(randNumber);
				m_Formula.replace(pos, 6, number);
				start = pos + number.size();
			}
			else
			{
				start = pos + 1;
			}
		}
	}
	while (pos != UString::npos);
}

bool MeasureCalc::GetMeasureValue(const WCHAR* str, int len, double* value, void* context)
{
	auto calc = (MeasureCalc*)context;
	if (auto* measure = calc->m_Skin->GetMeasure(UStringView(str, len)))
	{
		*value = measure->GetValue();
		return true;
	}

	if (_wcsnicmp(str, USTR("counter"), len) == 0)
	{
		*value = calc->m_Skin->GetUpdateCounter();
		return true;
	}
	else if (_wcsnicmp(str, USTR("random"), len) == 0)
	{
		*value = calc->GetRandom();
		return true;
	}

	// Skin::GetMathParserValue does this first, but we do it later here for BWC.
	UStringView variable(str, len);
	if (!variable.empty() && variable[0] == USTR('$'))
	{
		variable.remove_prefix(1);
		if (const auto result = calc->m_Skin->GetParser().GetDollarVariable(variable))
		{
			errno = 0;
			WCHAR* end = nullptr;
			const double parsedValue = wcstod(result->c_str(), &end);
			if (errno != ERANGE && end && *end == USTR('\0'))
			{
				*value = parsedValue;
				return true;
			}
		}
	}

	return false;
}

int MeasureCalc::GetRandom()
{
	if (m_LowBound == m_HighBound || m_LowBound > m_HighBound)
	{
		return m_LowBound;
	}
	else if (m_UniqueRandom)
	{
		if (m_UniqueNumbers.empty())
		{
			UpdateUniqueNumberList();
		}

		const int value = m_UniqueNumbers.back();
		m_UniqueNumbers.pop_back();
		return value;
	}
	else
	{
		std::uniform_int_distribution<int> distribution(m_LowBound, m_HighBound);
		return distribution(GetRandomEngine());
	}
}

void MeasureCalc::UpdateUniqueNumberList()
{
	const size_t range = (m_HighBound - m_LowBound) + 1;
	m_UniqueNumbers.resize(range);

	for (int i = 0; i < (int)range; ++i)
	{
		m_UniqueNumbers[i] = m_LowBound + i;
	}

	std::shuffle(m_UniqueNumbers.begin(), m_UniqueNumbers.end(), GetRandomEngine());
}
