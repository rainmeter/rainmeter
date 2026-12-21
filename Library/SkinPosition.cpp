// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "SkinPosition.h"
#include "Rainmeter.h"
#include "System.h"

void SkinPositionOption::ParseAnchorOption(int windowSize, float zoom)
{
	const auto anchorNumberEndPos = anchorOption.find_first_not_of(USTR("0123456789."));
	auto anchorNumber = (float)_wtof(anchorOption.substr(0, anchorNumberEndPos).c_str());

	anchorPercentage = anchorOption.find_last_of(USTR('%')) != UString::npos;
	anchorNumber = anchorPercentage ? (windowSize * zoom) * (anchorNumber / 100.0f) : (anchorNumber * zoom);

	anchorFromOpposite = anchorOption.find_last_of(oppositeChar) != UString::npos;
	anchorNumber = anchorFromOpposite ? (windowSize * zoom) - anchorNumber : anchorNumber;
	anchorPos = (int)anchorNumber;
}

void SkinPositionOption::SetAuthoredWindowOption(UString option)
{
	windowOption = std::move(option);
	authoredWindowOption = windowOption;
}

float SkinPositionOption::ParseWindowOption(const std::vector<MonitorInfo>& monitors)
{
	monitor.reset();

	const auto numberEndPos = windowOption.find_first_not_of(USTR("-0123456789."));
	const auto number = (float)_wtof(windowOption.substr(0, numberEndPos).c_str());

	// Accept modifiers only after the hash of potentially present variables.
	const auto percentagePos = windowOption.find_last_of(USTR('%'));
	const auto hashPos = windowOption.find_last_of(USTR('#'));
	percentage = percentagePos != UString::npos && (hashPos == UString::npos || hashPos < percentagePos);

	const auto oppositePos = windowOption.find_last_of(oppositeChar);
	fromOpposite = oppositePos != UString::npos && (hashPos == UString::npos || hashPos < oppositePos);

	const auto atPos = windowOption.find_last_of(USTR('@'));
	if (atPos != UString::npos && (hashPos == UString::npos || hashPos < atPos))
	{
		const auto monitorNumberEndPos = windowOption.find_first_not_of(USTR("0123456789"), atPos + 1);
		const auto monitorNumberString = windowOption.substr(atPos + 1, (monitorNumberEndPos != UString::npos) ? monitorNumberEndPos - atPos - 1 : UString::npos);
		if (!monitorNumberString.empty())
		{
			const int monitorNumber = _wtoi(monitorNumberString.c_str());
			if (monitorNumber >= 0 && (monitorNumber == 0 || monitorNumber <= (int)monitors.size() && monitors[monitorNumber - 1].active))
			{
				monitor = monitorNumber;
			}
		}
	}

	return number;
}

void SkinPositionOption::UpdateOptionValue(int logicalPos, int referenceOrigin, int referenceExtent)
{
	if (fromOpposite)
	{
		logicalPos = referenceOrigin + referenceExtent - logicalPos;
		logicalPos -= anchorPos;
	}
	else
	{
		logicalPos = logicalPos - referenceOrigin;
		logicalPos += anchorPos;
	}

	WCHAR buffer[64] = { 0 };
	if (percentage)
	{
		const float number = 100.0f * logicalPos / referenceExtent;
		_snwprintf_s(buffer, _TRUNCATE, USTR("%.5f%%"), number);
	}
	else
	{
		_itow_s(logicalPos, buffer, 10);
	}

	windowOption = buffer;

	if (fromOpposite)
	{
		windowOption += oppositeChar;
	}

	if (monitor)
	{
		windowOption += USTR('@');

		_itow_s(*monitor, buffer, 10);
		windowOption += buffer;
	}
}

int SkinPositionOption::ResolveLogicalPosition(float parsedValue, int referenceOrigin, int referenceExtent)
{
	const int offsetFromEdge = percentage ? (int)(referenceExtent * (parsedValue / 100.0f)) : (int)parsedValue;
	const int offsetFromOrigin = fromOpposite ? referenceExtent - offsetFromEdge : offsetFromEdge;
	return referenceOrigin + offsetFromOrigin - anchorPos;
}

POINT SkinPosition::ResolveVirtualizedPosition(int w, int h, float zoom, const MultiMonitorInfo& monitorsInfo)
{
	const auto& monitors = monitorsInfo.monitors;

	m_X.ParseAnchorOption(w, zoom);
	m_Y.ParseAnchorOption(h, zoom);
	const float parsedX = m_X.ParseWindowOption(monitors);
	const float parsedY = m_Y.ParseWindowOption(monitors);

	if (m_X.monitor.has_value() && !m_Y.monitor.has_value())
	{
		m_Y.monitor = m_X.monitor;
	}
	else if (!m_X.monitor.has_value() && m_Y.monitor.has_value())
	{
		m_X.monitor = m_Y.monitor;
	}

	const int monitorX = m_X.monitor.value_or(monitorsInfo.primary);
	const auto& monitorRectX = GetMonitorBoundsInOptionSpace(monitorsInfo, monitorX);
	const int logicalX = m_X.ResolveLogicalPosition(parsedX, monitorRectX.left, monitorRectX.right - monitorRectX.left);

	const int monitorY = m_Y.monitor.value_or(monitorsInfo.primary);
	const auto& monitorRectY = GetMonitorBoundsInOptionSpace(monitorsInfo, monitorY);
	const int logicalY = m_Y.ResolveLogicalPosition(parsedY, monitorRectY.top, monitorRectY.bottom - monitorRectY.top);

	return { logicalX, logicalY };
}

void SkinPosition::UpdateOptionValues(POINT position, int w, int h, float zoom, const MultiMonitorInfo& monitorsInfo)
{
	m_X.ParseAnchorOption(w, zoom);
	m_Y.ParseAnchorOption(h, zoom);

	const auto& monitorRectX = GetMonitorBoundsInOptionSpace(monitorsInfo, m_X.monitor.value_or(monitorsInfo.primary));
	m_X.UpdateOptionValue(position.x, monitorRectX.left, monitorRectX.right - monitorRectX.left);

	const auto& monitorRectY = GetMonitorBoundsInOptionSpace(monitorsInfo, m_Y.monitor.value_or(monitorsInfo.primary));
	m_Y.UpdateOptionValue(position.y, monitorRectY.top, monitorRectY.bottom - monitorRectY.top);
}

SkinPositionSpace SkinPosition::GetOptionSpace()
{
	return GetRainmeter().HasExeDpiOverride() ? SkinPositionSpace::Physical : SkinPositionSpace::Virtualized;
}

const RECT& SkinPosition::GetMonitorBoundsInOptionSpace(const MultiMonitorInfo& monitorsInfo, int monitor)
{
	const bool physical = GetOptionSpace() == SkinPositionSpace::Physical;
	if (monitor == 0)
	{
		return physical ? monitorsInfo.virtualScreen : monitorsInfo.logicalVirtualScreen;
	}

	const auto& info = monitorsInfo.monitors[monitor - 1];
	return physical ? info.screen : info.logicalScreen;
}

SkinPosition::SkinPosition() :
	m_X(USTR('R')),
	m_Y(USTR('B'))
{
}

POINT SkinPosition::AsPhysical(SIZE windowSize) const
{
	if (m_Space == SkinPositionSpace::Physical) return m_Pos;
	if (!m_ConvertedPos)
	{
		m_ConvertedPos = System::ConvertVirtualizedToPhysicalPosition(m_Pos, windowSize);
	}
	return *m_ConvertedPos;
}

POINT SkinPosition::AsVirtualized(HMONITOR monitor) const
{
	if (m_Space == GetOptionSpace()) return m_Pos;
	if (!m_ConvertedPos)
	{
		m_ConvertedPos = System::ConvertPhysicalToVirtualizedPosition(m_Pos, monitor);
	}
	return *m_ConvertedPos;
}

void SkinPosition::SetPhysical(POINT position, SkinPositionOrigin origin)
{
	if (origin == SkinPositionOrigin::Move) ClearAuthoredWindowOptions();

	m_Pos = position;
	ResetCache();
	m_Space = SkinPositionSpace::Physical;
}

void SkinPosition::SetVirtualized(POINT position, SkinPositionOrigin origin)
{
	if (origin == SkinPositionOrigin::Move) ClearAuthoredWindowOptions();

	m_Pos = position;
	ResetCache();
	m_Space = GetOptionSpace();
}

void SkinPosition::SetMonitor(std::optional<int> monitor, SkinPositionOrigin origin)
{
	if (origin == SkinPositionOrigin::Move) ClearAuthoredWindowOptions();

	m_X.monitor = monitor;
	m_Y.monitor = monitor;
}

void SkinPosition::RestoreAuthoredWindowOptions()
{
	if (m_X.authoredWindowOption) m_X.windowOption = *m_X.authoredWindowOption;
	if (m_Y.authoredWindowOption) m_Y.windowOption = *m_Y.authoredWindowOption;
}

void SkinPosition::ClearAuthoredWindowOptions()
{
	m_X.authoredWindowOption.reset();
	m_Y.authoredWindowOption.reset();
}
