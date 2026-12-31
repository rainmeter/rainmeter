// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasurePower.h"
#include "ConfigParser.h"
#include "Logger.h"
#include "../Common/HardwareUtil.h"
#include "Util.h"
#include <ctime>

MeasurePower::MeasurePower(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_State(PowerState::UNKNOWN),
	m_SuppressError(false),
	m_HasBeenUpdated(false),
	m_CachedBatteryLifeTime(0)
{
}

MeasurePower::~MeasurePower()
{
}

void MeasurePower::ReadOptions(ConfigParser::OptionReader& reader)
{
	Measure::ReadOptions(reader);

	PowerState oldState = m_State;
	UString oldFormat = m_Format;
	double maxValue = 0.0;

	UString value = reader.ReadString<"PowerState">(USTR(""));
	LPCWSTR state = value.c_str();
	if (_wcsicmp(USTR("ACLINE"), state) == 0)
	{
		m_State = PowerState::ACLINE;
		maxValue = 1.0;
	}
	else if (_wcsicmp(USTR("STATUS"), state) == 0)
	{
		m_State = PowerState::STATUS;
		maxValue = 4.0;
	}
	else if (_wcsicmp(USTR("STATUS2"), state) == 0)
	{
		m_State = PowerState::STATUS2;
		maxValue = 255.0;
	}
	else if (_wcsicmp(USTR("LIFETIME"), state) == 0)
	{
		m_State = PowerState::LIFETIME;
		reader.ReadString<"Format">(m_Format, USTR("%H:%M"));

		if (const auto status = HardwareUtil::GetPowerStatus())
		{
			maxValue = status->batteryFullLifetime;
		}
	}
	else if (_wcsicmp(USTR("MHZ"), state) == 0)
	{
		m_State = PowerState::MHZ;
	}
	else if (_wcsicmp(USTR("HZ"), state) == 0)
	{
		m_State = PowerState::HZ;
	}
	else if (_wcsicmp(USTR("PERCENT"), state) == 0)
	{
		m_State = PowerState::PERCENT;
		maxValue = 100.0;
	}
	else
	{
		m_State = PowerState::UNKNOWN;
	}

	ApplyDefaultMaxValue(reader, maxValue, oldState != m_State);

	if (m_HasBeenUpdated)
	{
		m_SuppressError = oldState == m_State && _wcsicmp(oldFormat.c_str(), m_Format.c_str()) == 0;
	}
}

void MeasurePower::UpdateValue()
{
	m_HasBeenUpdated = true;

	uint32_t error = 0;
	if (m_State == PowerState::HZ || m_State == PowerState::MHZ)
	{
		if (const auto frequency = HardwareUtil::GetProcessorFrequency(&error))
		{
			m_Value = m_State == PowerState::MHZ ? *frequency / 1000000.0 : (double)*frequency;
		}
		else
		{
			m_Value = 0.0;
			LogProcessorPowerError(error);
		}

		return;
	}

	if (const auto status = HardwareUtil::GetPowerStatus(&error))
	{
		switch (m_State)
		{
		case PowerState::ACLINE:
			m_Value = status->onAC ? 1.0 : 0.0;
			return;

		case PowerState::STATUS:
			if (status->batteryFlags & HardwareUtil::BatteryMissing)
			{
				m_Value = 0.0;	// No battery
			}
			else if (status->batteryFlags & HardwareUtil::BatteryCharging)
			{
				m_Value = 1.0;	// Charging
			}
			else if (status->batteryFlags & HardwareUtil::BatteryCritical)
			{
				m_Value = 2.0;	// Critical
			}
			else if (status->batteryFlags & HardwareUtil::BatteryLow)
			{
				m_Value = 3.0;	// Low
			}
			else if (status->batteryFlags == 0 || status->batteryFlags & HardwareUtil::BatteryHigh)
			{
				m_Value = 4.0;	// Medium/High
			}
			else
			{
				m_Value = 0.0;
			}
			return;

		case PowerState::STATUS2:
			m_Value = status->batteryFlags;
			return;

		case PowerState::LIFETIME:
			m_CachedBatteryLifeTime = status->batteryLifetime;
			m_Value = status->batteryLifetime;
			return;

		case PowerState::PERCENT:
			m_Value = status->batteryPercent == UINT8_MAX ? 100.0 : status->batteryPercent;
			return;

		default:
			break;
		}
	}
	else
	{
		LogPowerStatusError(error);
	}

	m_Value = 0.0;
}

std::optional<UStringView> MeasurePower::GetStringValue()
{
	if (m_State == PowerState::LIFETIME)
	{
		uint32_t value = m_CachedBatteryLifeTime;
		if (value == UINT32_MAX)
		{
			return CheckSubstitute(USTR("Unknown"));
		}

		tm time = { 0 };
		time.tm_sec = value % 60;
		time.tm_min = (value / 60) % 60;
		time.tm_hour = value / 60 / 60;

		_invalid_parameter_handler oldHandler = _set_thread_local_invalid_parameter_handler(RmNullCRTInvalidParameterHandler);
		_CrtSetReportMode(_CRT_ASSERT, 0);

		static WCHAR s_Buffer[128];
		errno = 0;
		wcsftime(s_Buffer, _countof(s_Buffer), m_Format.c_str(), &time);
		if (errno == EINVAL)
		{
			s_Buffer[0] = USTR('\0');
		}

		_set_thread_local_invalid_parameter_handler(oldHandler);

		return CheckSubstitute(s_Buffer);
	}

	return std::nullopt;
}

void MeasurePower::LogProcessorPowerError(uint32_t status)
{
	if (!m_SuppressError)
	{
		LogErrorF(this, USTR("Processor power status error: 0x%08x"), status);
		m_SuppressError = true;
	}
}

void MeasurePower::LogPowerStatusError(uint32_t error)
{
	if (!m_SuppressError)
	{
		LogErrorF(this, USTR("Power status error: %u"), error);
		m_SuppressError = true;
	}
}
