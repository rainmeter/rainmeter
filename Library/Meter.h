// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/Gfx/Types.h"
#include "../Common/WinTypes.h"
#include "BevelType.h"
#include <vector>
#include "../Common/String.h"
#include <memory>
#include "ConfigParser.h"
#include "Mouse.h"
#include "Skin.h"
#include "Section.h"
#include "Measure.h"
#include "../Common/Gfx/RenderTexture.h"

class Measure;

class __declspec(novtable) Meter : public Section
{
public:
	virtual ~Meter();

	Meter(const Meter& other) = delete;

	UINT GetBaseTypeID() override { return TypeID<Meter>(); }

	virtual void Initialize();
	virtual void InvalidateDeviceResources();

	using Section::ReadOptions;
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void ReadContainerOptions(ConfigParser::OptionReader& reader);

	virtual bool Update();
	virtual bool Draw(Gfx::Canvas& canvas);
	virtual bool HasActiveTransition() { return false; }

	virtual int GetX(bool abs = false);
	virtual int GetY(bool abs = false);
	virtual int GetW() { return m_Hidden ? 0 : m_W; }
	virtual int GetH() { return m_Hidden ? 0 : m_H; }

	RECT GetMeterRect();
	Gfx::Rect GetMeterRectPadding();
	int GetWidthPadding() { return (int)m_Padding.right; }
	int GetHeightPadding() { return (int)m_Padding.bottom; }

	bool GetMeterVisibleRect(RECT& rect);

	// Only valid for a container, i.e. when IsContainer() is true.
	Gfx::RenderTexture* GetContainerContentTexture() { return m_Container->contentTexture.get(); }
	Gfx::RenderTexture* GetContainerTexture() { return m_Container->texture.get(); }
	const std::vector<Meter*>& GetContainerItems() { return m_Container->items; }

	void AddContainerItem(Meter* item);
	void RemoveContainerItem(Meter* item);
	bool IsContained() { return m_ContainerMeter != nullptr; }
	bool IsContainer() { return m_Container != nullptr; }
	Meter* GetContainerMeter() { return m_ContainerMeter; }
	void ResizeContainerTextures();
	bool HitTestContainer(int& x, int& y) { return m_ContainerMeter ? m_ContainerMeter->HitTest(x, y) : true; }

	void SetX(int x);
	void SetY(int y);
	void SetW(int w);
	void SetH(int h);

	void SetRelativeMeter(Meter* meter) { m_RelativeMeter = meter; }

	Mouse& GetMouse() { return m_Mouse; }
	bool HasMouseAction() { return m_Mouse.HasButtonAction() || m_Mouse.HasScrollAction(); }
	void DisableMouseAction(const UString& options) { m_Mouse.DisableMouseAction(options); }
	void ClearMouseAction(const UString& options) { m_Mouse.ClearMouseAction(options); }
	void EnableMouseAction(const UString& options) { m_Mouse.EnableMouseAction(options); }
	void ToggleMouseAction(const UString& options) { m_Mouse.ToggleMouseAction(options); }

#ifdef _WIN32
	void UpdateToolTip();
	void DisableToolTip() { m_ToolTipDisabled = true; UpdateToolTip(); }
	void ResetToolTip() { m_ToolTipDisabled = false; UpdateToolTip(); }
#endif  // _WIN32

	void Hide();
	void Show();
	bool IsHidden() { return m_Hidden; }

	const Gfx::Transform& GetTransformationMatrix() { return m_Transformation; }

	virtual bool HitTest(int x, int y);

	void SetMouseOver(bool over) { m_MouseOver = over; }
	bool IsMouseOver() { return m_MouseOver; }

	static Meter* Create(const WCHAR* meter, Skin* skin, const WCHAR* name);

	static void DrawBevel(Gfx::Canvas& canvas, const Gfx::Rect& rect, const Gfx::Color& light, const Gfx::Color& dark, const bool offsetMode);

protected:

	enum METER_ALIGNMENT
	{
		ALIGN_LEFT,				// Same as LeftTop
		ALIGN_RIGHT,			// Same as RightTop
		ALIGN_CENTER,			// Same as CenterTop
		ALIGN_LEFTBOTTOM,
		ALIGN_RIGHTBOTTOM,
		ALIGN_CENTERBOTTOM,
		ALIGN_LEFTCENTER,
		ALIGN_RIGHTCENTER,
		ALIGN_CENTERCENTER
	};

	enum METER_POSITION
	{
		POSITION_ABSOLUTE,
		POSITION_RELATIVE_TL,
		POSITION_RELATIVE_BR
	};

#ifdef _WIN32
	struct ToolTipData
	{
		UString text;
		UString title;
		UString icon;
		unsigned int width = 0;
		bool type = false;
		bool hidden = false;
		HWND handle = nullptr;

		~ToolTipData() { if (handle) DestroyWindow(handle); }
	};
#endif  // _WIN32

	Meter(Skin* skin, const WCHAR* name);

	virtual void BindMeasures(ConfigParser::OptionReader& reader);

	virtual bool IsFixedSize(bool overwrite = false) { return true; }

	bool BindPrimaryMeasure(ConfigParser::OptionReader& reader, bool optional);
	void BindSecondaryMeasures(ConfigParser::OptionReader& reader);

#ifdef _WIN32
	HWND GetToolTipWindow() { return m_ToolTip ? m_ToolTip->handle : nullptr; }
	void CreateToolTip();
#endif  // _WIN32

	bool ReplaceMeasures(UString& str, AUTOSCALE autoScale = AUTOSCALE_ON, double scale = 1.0, int decimals = 0, bool percentual = false);

	std::vector<Measure*> m_Measures;
	int m_X;
	int m_Y;
	int m_W;
	int m_H;
	bool m_Hidden;
	bool m_WDefined;
	bool m_HDefined;
	Meter* m_RelativeMeter;

	Gfx::Transform m_Transformation;

#ifdef _WIN32
	std::unique_ptr<ToolTipData> m_ToolTip;
	bool m_ToolTipDisabled;  // Selected skins disable all tooltips

#endif  // _WIN32

	Mouse m_Mouse;

	bool m_MouseOver;

	METER_POSITION m_RelativeX;
	METER_POSITION m_RelativeY;

	BEVELTYPE m_SolidBevel;
	Gfx::Color m_BevelColor;
	Gfx::Color m_BevelColor2;

	Gfx::Color m_SolidColor;
	Gfx::Color m_SolidColor2;
	FLOAT m_SolidAngle;
	Gfx::Rect m_Padding;
	bool m_AntiAlias;
	bool m_Initialized;

	struct ContainerData
	{
		std::vector<Meter*> items;
		std::unique_ptr<Gfx::RenderTexture> contentTexture;
		std::unique_ptr<Gfx::RenderTexture> texture;
	};

	Meter* m_ContainerMeter;
	std::unique_ptr<ContainerData> m_Container;
};
