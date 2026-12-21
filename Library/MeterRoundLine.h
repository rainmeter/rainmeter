// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/Gfx/Types.h"
#include "Meter.h"

class MeterRoundLine : public Meter
{
public:
	MeterRoundLine(Skin* skin, const WCHAR* name);
	virtual ~MeterRoundLine();

	MeterRoundLine(const MeterRoundLine& other) = delete;
	MeterRoundLine& operator=(MeterRoundLine other) = delete;

	UINT GetTypeID() override { return TypeID<MeterRoundLine>(); }

	bool Update() override;
	bool Draw(Gfx::Canvas& canvas) override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void BindMeasures(ConfigParser::OptionReader& reader) override;

private:
	bool m_Solid;
	double m_LineWidth;
	double m_LineLength;
	double m_LineStart;
	double m_StartAngle;
	double m_RotationAngle;
	bool m_CntrlAngle;
	bool m_CntrlLineStart;
	bool m_CntrlLineLength;
	double m_LineStartShift;
	double m_LineLengthShift;
	UINT m_ValueRemainder;
	Gfx::Color m_LineColor;
	double m_Value;
};
