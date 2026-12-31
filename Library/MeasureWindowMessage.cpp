// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeasureWindowMessage.h"
#include "CommandHandler.h"
#include "ConfigParser.h"
#include "Logger.h"

MeasureWindowMessage::MeasureWindowMessage(Skin* skin, const WCHAR* name) : Measure(skin, name),
	m_WindowName(),
	m_WindowClass(),
	m_StringValue(),
	m_WParam(0),
	m_LParam(0),
	m_Message(0)
{
	static const bool s_BangsRegistered = []()
	{
		REGISTER_MEASURE_BANG(MeasureWindowMessage, Send, L"WindowMessage:Send");
		return true;
	} ();
}

MeasureWindowMessage::~MeasureWindowMessage()
{
}

void MeasureWindowMessage::ReadOptions(ConfigParser::OptionReader& reader)
{
	Measure::ReadOptions(reader);
	ApplyDefaultMaxValue(reader);

	reader.ReadString<"WindowName">(m_WindowName, L"");
	reader.ReadString<"WindowClass">(m_WindowClass, L"");

	m_Message = 0;
	m_WParam = 0;
	m_LParam = 0;

	UINT message = 0;
	UINT wParam = 0;
	UINT lParam = 0;
	const std::wstring& windowMessage = reader.ReadString<"WindowMessage">(L"");
	if (swscanf_s(windowMessage.c_str(), L"%u %u %u", &message, &wParam, &lParam) == 3)
	{
		m_Message = message;
		m_WParam = wParam;
		m_LParam = lParam;
	}
}

void MeasureWindowMessage::UpdateValue()
{
	m_Value = 0.0;

	HWND hwnd = FindTargetWindow();
	if (hwnd)
	{
		if (m_Message == 0)
		{
			WCHAR buffer[256] = { 0 };
			GetWindowText(hwnd, buffer, _countof(buffer));
			m_StringValue = buffer;
		}
		else
		{
			m_Value = (double)SendMessage(hwnd, m_Message, m_WParam, m_LParam);
		}
	}
	else if (m_Message == 0)
	{
		m_StringValue.clear();
	}
}

std::optional<std::wstring_view> MeasureWindowMessage::GetStringValue()
{
	if (m_Message == 0)
	{
		return CheckSubstitute(m_StringValue);
	}

	return std::nullopt;
}

void MeasureWindowMessage::Command(const std::wstring& command)
{
	const WCHAR* args = command.c_str();
	const WCHAR* pos = wcschr(args, L' ');
	if (pos)
	{
		const size_t len = pos - args;
		if (_wcsnicmp(args, L"SendMessage", len) == 0)
		{
			++pos;

			UINT message = 0;
			UINT wParam = 0;
			UINT lParam = 0;
			if (swscanf_s(pos, L"%u %u %u", &message, &wParam, &lParam) == 3)
			{
				Send(message, wParam, lParam);
			}
			else
			{
				LogWarningF(this, L"Incorrect number of arguments for bang");
			}

			return;
		}
	}

	LogWarningF(this, L"Unknown bang");
}

void MeasureWindowMessage::Send(UINT message, UINT wParam, UINT lParam)
{
	HWND hwnd = FindTargetWindow();
	if (hwnd)
	{
		PostMessage(hwnd, message, wParam, lParam);
	}
	else
	{
		LogErrorF(this, L"Unable to find window");
	}
}

HWND MeasureWindowMessage::FindTargetWindow() const
{
	return FindWindow(
		m_WindowClass.empty() ? nullptr : m_WindowClass.c_str(),
		m_WindowName.empty() ? nullptr : m_WindowName.c_str());
}
