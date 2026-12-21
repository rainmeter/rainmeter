// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "../Common/Gfx/Types.h"
#include "Meter.h"
#include "GeneralImage.h"

class MeterHistogram : public Meter
{
public:
	MeterHistogram(Skin* skin, const WCHAR* name);
	virtual ~MeterHistogram();

	MeterHistogram(const MeterHistogram& other) = delete;
	MeterHistogram& operator=(MeterHistogram other) = delete;

	UINT GetTypeID() override { return TypeID<MeterHistogram>(); }

	void Initialize() override;
	virtual void InvalidateDeviceResources() override;
	bool Update() override;
	bool Draw(Gfx::Canvas& canvas) override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void BindMeasures(ConfigParser::OptionReader& reader) override;

	bool IsFixedSize(bool overwrite = false) override { return m_PrimaryImageName.empty(); }

private:
	void DisposeBuffer();
	void CreateBuffer();

	Gfx::Color m_PrimaryColor;
	Gfx::Color m_SecondaryColor;
	Gfx::Color m_OverlapColor;

	int m_MeterPos;							// New value placement position
	bool m_Autoscale;
	bool m_Flip;

	UString m_PrimaryImageName;
	UString m_SecondaryImageName;
	UString m_OverlapImageName;

	GeneralImage m_PrimaryImage;
	GeneralImage m_SecondaryImage;
	GeneralImage m_OverlapImage;

	double* m_PrimaryValues;
	double* m_SecondaryValues;

	double m_MaxPrimaryValue;
	double m_MinPrimaryValue;
	double m_MaxSecondaryValue;
	double m_MinSecondaryValue;

	bool m_SizeChanged;

	bool m_GraphStartLeft;
	bool m_GraphHorizontalOrientation;

	static const WCHAR* c_PrimaryOptionArray[GeneralImage::OptionCount];
	static const WCHAR* c_SecondaryOptionArray[GeneralImage::OptionCount];
	static const WCHAR* c_BothOptionArray[GeneralImage::OptionCount];
};
