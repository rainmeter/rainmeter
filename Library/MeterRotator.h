// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Meter.h"
#include "GeneralImage.h"

class MeterRotator : public Meter
{
public:
	MeterRotator(Skin* skin, const WCHAR* name);
	virtual ~MeterRotator();

	MeterRotator(const MeterRotator& other) = delete;
	MeterRotator& operator=(MeterRotator other) = delete;

	UINT GetTypeID() override { return TypeID<MeterRotator>(); }

	void Initialize() override;
	virtual void InvalidateDeviceResources() override;
	bool Update() override;
	bool Draw(Gfx::Canvas& canvas) override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;

private:
	GeneralImage m_Image;
	UString m_ImageName;

	double m_OffsetX;
	double m_OffsetY;
	double m_StartAngle;
	double m_RotationAngle;
	UINT m_ValueRemainder;
	double m_Value;
};
