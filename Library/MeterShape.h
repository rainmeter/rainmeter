// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "../Common/Gfx/Types.h"
#include "../Common/Map.h"
#include "../Common/StringParser.h"
#include "../Common/Gfx/Shape.h"
#include "Meter.h"

class MeterShape : public Meter
{
public:
	MeterShape(Skin* skin, const WCHAR* name);
	virtual ~MeterShape();

	MeterShape(const MeterShape& other) = delete;
	MeterShape& operator=(MeterShape other) = delete;

	UINT GetTypeID() override { return TypeID<MeterShape>(); }

	virtual bool Update();
	virtual bool Draw(Gfx::Canvas& canvas);
	virtual void InvalidateDeviceResources() override;

	bool HitTest(int x, int y);

protected:
	void ReadOptions(ConfigParser::OptionReader& reader) override;
	void BindMeasures(ConfigParser::OptionReader& reader) override;

private:
	void Dispose();

	bool CreateShape(std::wstring_view definition, ConfigParser& parser, ConfigParser::OptionReader& reader, bool& isCombined, size_t keyId);
	bool CreateCombinedShape(ConfigParser& parser, size_t shapeId, std::wstring& options);

	void ParseModifiers(Gfx::Shape& shape, StringParser& modifiers, ConfigParser& parser, ConfigParser::OptionReader& reader, bool recursive, size_t shapeId);
	bool ParseTransformModifers(ConfigParser& parser, Gfx::Shape& shape, StringParser& transform, size_t shapeId);
	bool ParseGradient(Gfx::Shape& shape, ConfigParser& parser, Gfx::BrushType type, std::wstring_view options, bool altGamma, bool isStroke);
	bool ParsePath(ConfigParser& parser, std::wstring_view options, Gfx::FillMode fillMode, size_t shapeId);
	std::wstring ReadShapeOption(ConfigParser::OptionReader& reader, std::wstring_view key);

	std::vector<Gfx::Shape> m_Shapes;
	ankerl::unordered_dense::map<IniOptionID, std::wstring> m_ShapeOptions;
};
