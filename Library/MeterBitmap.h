// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Meter.h"
#include "GeneralImage.h"

class MeterBitmap : public Meter
{
public:
	MeterBitmap(Skin* skin, const WCHAR* name);
	virtual ~MeterBitmap();

	MeterBitmap(const MeterBitmap& other) = delete;
	MeterBitmap& operator=(MeterBitmap other) = delete;

	UINT GetTypeID() override { return TypeID<MeterBitmap>(); }

	bool HitTest(int x, int y) override;

	void Initialize() override;
	virtual void InvalidateDeviceResources() override;
	bool Update() override;
	bool Draw(Gfx::Canvas& canvas) override;
	bool HasActiveTransition() override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;

private:
	GeneralImage m_Image;
	UString m_ImageName;

	bool m_ZeroFrame;			// If true, the first frame is only shown when the measured value is zero
	int m_FrameCount;
	int m_TransitionFrameCount;	// Number of transition frames (per one frame) in the bitmap
	METER_ALIGNMENT m_Align;
	bool m_Extend;				// If true, bitmaps extend horizontally and are used like numbers
	int m_Separation;
	int m_Digits;
	double m_Value;

	ULONGLONG m_TransitionStartTicks;
	double m_TransitionStartValue;
};
