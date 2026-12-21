// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "../Common/Gfx/Types.h"
#include "Meter.h"
#include "GeneralImage.h"

class MeterBar : public Meter
{
public:
	MeterBar(Skin* skin, const WCHAR* name);
	virtual ~MeterBar();

	MeterBar(const MeterBar& other) = delete;
	MeterBar& operator=(MeterBar other) = delete;

	UINT GetTypeID() override { return TypeID<MeterBar>(); }

	void Initialize() override;
	virtual void InvalidateDeviceResources() override;
	bool Update() override;
	bool Draw(Gfx::Canvas& canvas) override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;

	bool IsFixedSize(bool overwrite = false) override { return !m_Image.IsLoaded(); }

private:
	enum ORIENTATION
	{
		HORIZONTAL,
		VERTICAL
	};

	GeneralImage m_Image;
	UString m_ImageName;

	Gfx::Color m_Color;
	ORIENTATION m_Orientation;	// Growth direction
	double m_Value;
	int m_Border;
	bool m_Flip;
};
