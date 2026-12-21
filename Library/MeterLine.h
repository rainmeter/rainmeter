// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/Gfx/Types.h"
#include "Meter.h"

class MeterLine : public Meter
{
public:
	MeterLine(Skin* skin, const WCHAR* name);
	virtual ~MeterLine();

	MeterLine(const MeterLine& other) = delete;
	MeterLine& operator=(MeterLine other) = delete;

	UINT GetTypeID() override { return TypeID<MeterLine>(); }

	void Initialize() override;
	bool Update() override;
	bool Draw(Gfx::Canvas& canvas) override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void BindMeasures(ConfigParser::OptionReader& reader) override;

private:
	std::vector<Gfx::Color> m_Colors;
	std::vector<double> m_ScaleValues;

	bool m_Autoscale;
	bool m_HorizontalLines;
	bool m_Flip;
	double m_LineWidth;
	Gfx::Color m_HorizontalColor;
	Gfx::StrokeTransform m_StrokeType;
	Gfx::LineJoin m_LineJoin;
	FLOAT m_MiterLimit;

	std::vector<std::vector<double>> m_AllValues;
	int m_CurrentPos;

	bool m_GraphStartLeft;
	bool m_GraphHorizontalOrientation;
};
