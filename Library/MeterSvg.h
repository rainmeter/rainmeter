// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/FileUtil.h"
#include "../Common/String.h"
#include "Meter.h"
#include "AspectRatioMode.h"
#include <memory>
#include <vector>

namespace Gfx {
class Svg;
}

class MeterSvg : public Meter
{
public:
	MeterSvg(Skin* skin, const WCHAR* name);
	virtual ~MeterSvg();

	MeterSvg(const MeterSvg& other) = delete;
	MeterSvg& operator=(MeterSvg other) = delete;

	virtual UINT GetTypeID() { return TypeID<MeterSvg>(); }

	virtual void Initialize();
	virtual void InvalidateDeviceResources() override;
	virtual bool Update();
	virtual bool Draw(Gfx::Canvas& canvas);

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void BindMeasures(ConfigParser::OptionReader& reader) override;
	virtual bool IsFixedSize(bool overwrite = false)
	{
		return overwrite ? true : m_SvgImage.empty();
	}

private:
	struct SvgAttribute
	{
		UString selector;
		UString attribute;
		UString value;

		bool operator==(const SvgAttribute&) const = default;
	};

	bool LoadSvg();
	void ApplySvgAttributes();
	void UpdateSize();

	UString m_SvgImage;
	std::vector<SvgAttribute> m_SvgAttributes;
	std::unique_ptr<Gfx::Svg> m_Svg;
	std::optional<FileUtil::FileInfo> m_FileInfo;
	AspectRatioMode m_AspectRatioMode;
	bool m_LoadAttempted;
	bool m_NeedsRedraw;
};
