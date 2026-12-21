// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/String.h"
#include "Meter.h"
#include "GeneralImage.h"
#include "AspectRatioMode.h"

class MeterImage : public Meter
{
public:
	MeterImage(Skin* skin, const WCHAR* name);
	virtual ~MeterImage();

	MeterImage(const MeterImage& other) = delete;
	MeterImage& operator=(MeterImage other) = delete;

	UINT GetTypeID() override { return TypeID<MeterImage>(); }

	void Initialize() override;
	virtual void InvalidateDeviceResources() override;
	bool Update() override;
	bool Draw(Gfx::Canvas& canvas) override;

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void BindMeasures(ConfigParser::OptionReader& reader) override;

	bool IsFixedSize(bool overwrite = false) override { return overwrite ? true : m_ImageName.empty(); }

private:
	void LoadImage(const UString& imageName, bool bLoadAlways);

	GeneralImage m_Image;
	UString m_ImageName;
	UString m_ImageNameResult;

	GeneralImage m_MaskImage;
	UString m_MaskImageName;

	bool m_NeedsRedraw;
	bool m_Tile;
	AspectRatioMode m_AspectRatioMode;

	RECT m_ScaleMargins;

	static const WCHAR* c_MaskOptionArray[GeneralImage::OptionCount];
};
