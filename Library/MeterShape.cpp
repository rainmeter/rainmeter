// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeterShape.h"
#include "Logger.h"
#include "../Common/Gfx/Util/Geometry.h"
#include "../Common/Gfx/Shape.h"

namespace {

// The parts of a shape option are separated by a delimiter, and may contain formulas with
// delimiters of their own. Returns nullopt once every part has been consumed, treating a trailing
// part that contains only whitespace as if it was not there.
std::optional<UStringView> ConsumeValue(StringParser& values, WCHAR delimiter = USTR(','))
{
	values.ConsumeWhitespace();
	if (values.IsConsumed()) return std::nullopt;

	return values.ConsumeUntilOrRest(
		delimiter, StringParser::SkipWhitespace | StringParser::SkipNestedParentheses);
}

// A shape option is a '|' separated list of a shape definition and its modifiers. Returns the next
// non-empty option, or an empty view once consumed.
UStringView ConsumeOption(StringParser& options)
{
	while (const auto option = ConsumeValue(options, USTR('|')))
	{
		if (!option->empty()) return *option;
	}

	return {};
}

// Reads the next value of a shape definition. Returns false if there is none, leaving |value|
// unchanged.
bool ReadValue(ConfigParser& parser, StringParser& values, FLOAT& value, double defValue = 0.0)
{
	const auto next = ConsumeValue(values);
	if (!next) return false;

	value = (FLOAT)parser.ParseDouble(*next, defValue);
	return true;
}

// Reads a pair of values, such as a transform anchor. Both are left unchanged unless both are read.
bool ReadValuePair(ConfigParser& parser, StringParser& values, FLOAT& x, FLOAT& y)
{
	FLOAT valueX = 0.0f;
	FLOAT valueY = 0.0f;
	if (!ReadValue(parser, values, valueX) || !ReadValue(parser, values, valueY)) return false;

	x = valueX;
	y = valueY;
	return true;
}

// As ReadValue, but "*" also leaves |value| unchanged, which is how the default of a value derived
// from the earlier ones is requested.
bool ReadValueOrDefault(ConfigParser& parser, StringParser& values, FLOAT& value)
{
	const auto next = ConsumeValue(values);
	if (!next) return false;

	if (!next->starts_with(USTR('*'))) value = (FLOAT)parser.ParseDouble(*next, 0.0);
	return true;
}

bool ReadFlag(ConfigParser& parser, StringParser& values, bool& flag)
{
	const auto next = ConsumeValue(values);
	if (!next) return false;

	flag = parser.ParseInt(*next, 0) == 0;
	return true;
}

bool ReadFlagOrDefault(ConfigParser& parser, StringParser& values, bool& flag)
{
	const auto next = ConsumeValue(values);
	if (!next) return false;

	if (!next->starts_with(USTR('*'))) flag = parser.ParseInt(*next, 0) == 0;
	return true;
}

// Reads the identifier of a "ShapeN" reference, which is one based.
size_t ReadShapeId(StringParser& shape)
{
	const int id = shape.ConsumeInt(StringParser::SkipWhitespace).value_or(0) - 1;
	return id < 0 ? (size_t)0 : (size_t)id;
}

const WCHAR* GetShapeName(size_t shapeId)
{
	if (shapeId == 0) return USTR("Shape");

	static WCHAR name[32];
	_snwprintf_s(name, _TRUNCATE, USTR("Shape%zu"), shapeId + 1);
	return name;
}

}  // namespace

MeterShape::MeterShape(Skin* skin, const WCHAR* name) : Meter(skin, name),
	m_Shapes(),
	m_ShapeOptions()
{
	Meter::Initialize();
}

MeterShape::~MeterShape()
{
	Dispose();
}

void MeterShape::Dispose()
{
	m_Shapes.clear();
}

void MeterShape::InvalidateDeviceResources()
{
	Meter::InvalidateDeviceResources();

	for (auto& shape : m_Shapes)
	{
		shape.InvalidateDeviceResources();
	}
}

void MeterShape::ReadOptions(ConfigParser::OptionReader& reader)
{
	auto& parser = m_Skin->GetParser();
	Meter::ReadOptions(reader);

	bool shapeOptionsChanged = m_ShapeOptions.empty();
	for (auto& option : m_ShapeOptions)
	{
		const auto& value = reader.ReadString(option.first, USTR(""));
		if (value != option.second) shapeOptionsChanged = true;
		option.second = value;
	}

	if (shapeOptionsChanged)
	{
		Dispose();

		std::map<size_t, UString> combinedShapes;

		WCHAR key[32] = USTR("Shape");
		for (size_t i = 1; ; ++i)
		{
			if (i > 1) _snwprintf_s(key, _TRUNCATE, USTR("Shape%zu"), i);
			// Cache the first empty ShapeN option so newly added shapes are detected.
			auto shape = ReadShapeOption(reader, key);
			if (shape.empty()) break;

			StringParser options(shape);
			const auto definition = ConsumeOption(options);

			bool isCombined = false;
			if (!CreateShape(definition, parser, reader, isCombined, i - 1)) break;

			// If the shape is combined with another, process later once all shapes have been read.
			if (isCombined)
			{
				combinedShapes.emplace(i - 1, std::move(shape));
			}
			else
			{
				ParseModifiers(m_Shapes[i - 1], options, parser, reader, false, i - 1);
			}
		}

		for (auto& shape : combinedShapes)
		{
			if (!CreateCombinedShape(parser, shape.first, shape.second)) break;
		}
	}

	// Adjust width/height if necessary
	if (!m_WDefined || !m_HDefined)
	{
		int newW = 0;
		int newH = 0;

		for (const auto& shape : m_Shapes)
		{
			if (shape.IsCombined()) continue;

			Gfx::Rect bounds = shape.GetBounds();
			int shapeW = (int)ceil(bounds.right);  // Account for 'half-pixels'
			int shapeH = (int)ceil(bounds.bottom);
			if (newW < shapeW) newW = shapeW;
			if (newH < shapeH) newH = shapeH;
		}

		m_W = newW + GetWidthPadding();
		m_H = newH + GetHeightPadding();
	}
}

UString MeterShape::ReadShapeOption(ConfigParser::OptionReader& reader, UStringView key)
{
	const auto option = IniNameRegistry::InternOption(key);
	auto iter = m_ShapeOptions.find(option);
	if (iter != m_ShapeOptions.end()) return iter->second;

	const auto& value = reader.ReadString(option, USTR(""));
	m_ShapeOptions.emplace(option, value);
	return value;
}

bool MeterShape::Update()
{
	if (Meter::Update())
	{
		return true;
	}

	return false;
}

bool MeterShape::Draw(Gfx::Canvas& canvas)
{
	if (!Meter::Draw(canvas)) return false;

	auto padding = GetMeterRectPadding();

	canvas.SetAntiAliasing(true);  // Temporary

	for (auto& shape : m_Shapes)
	{
		if (!shape.IsCombined())
		{
			canvas.DrawGeometry(shape, (int)padding.left, (int)padding.top);
		}
	}

	return true;
}

bool MeterShape::HitTest(int x, int y)
{
	if (!Meter::HitTestContainer(x, y))
	{
		return false;
	}

	const Gfx::Transform& matrix = GetTransformationMatrix();

	Gfx::Point point = Gfx::Point((FLOAT)(x - Meter::GetX()), (FLOAT)(y - Meter::GetY()));
	for (auto& shape : m_Shapes)
	{
		if (!shape.IsCombined() && shape.ContainsPoint(point, matrix))
		{
			return true;
		}
	}

	return false;
}

void MeterShape::BindMeasures(ConfigParser::OptionReader& reader)
{
	if (BindPrimaryMeasure(reader, true))
	{
		BindSecondaryMeasures(reader);
	}
}

bool MeterShape::CreateShape(UStringView definition, ConfigParser& parser, ConfigParser::OptionReader& reader, bool& isCombined, size_t keyId)
{
	auto addShape = [&](std::optional<Gfx::Shape> shape) -> bool
	{
		if (shape)
		{
			m_Shapes.emplace_back(std::move(*shape));
			return true;
		}

		LogErrorF(this, USTR("Could not create shape: %s"), GetShapeName(keyId));
		return false;
	};

	StringParser values(definition);
	if (values.Consume(USTR("Rectangle")))
	{
		FLOAT x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
		if (!ReadValue(parser, values, x) || !ReadValue(parser, values, y) ||
			!ReadValue(parser, values, w) || !ReadValue(parser, values, h))
		{
			LogErrorF(this, USTR("%s: Rectangle has too few parameters"), GetShapeName(keyId));
			return false;
		}

		FLOAT xRadius = 0.0f;
		if (!ReadValue(parser, values, xRadius))
		{
			return addShape(Gfx::Shape::Rectangle(x, y, w, h));
		}

		FLOAT yRadius = xRadius;
		ReadValue(parser, values, yRadius);

		return addShape(Gfx::Shape::RoundedRectangle(x, y, w, h, xRadius, yRadius));
	}
	else if (values.Consume(USTR("Ellipse")))
	{
		FLOAT x = 0.0f, y = 0.0f, xRadius = 0.0f;
		if (!ReadValue(parser, values, x) || !ReadValue(parser, values, y) ||
			!ReadValue(parser, values, xRadius))
		{
			LogErrorF(this, USTR("%s: Ellipse has too few parameters"), GetShapeName(keyId));
			return false;
		}

		FLOAT yRadius = xRadius;
		ReadValue(parser, values, yRadius);

		return addShape(Gfx::Shape::Ellipse(x, y, xRadius, yRadius));
	}
	else if (values.Consume(USTR("Line")))
	{
		FLOAT x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
		if (!ReadValue(parser, values, x1) || !ReadValue(parser, values, y1) ||
			!ReadValue(parser, values, x2) || !ReadValue(parser, values, y2))
		{
			LogErrorF(this, USTR("%s: Line has too few parameters"), GetShapeName(keyId));
			return false;
		}

		return addShape(Gfx::Shape::Line(x1, y1, x2, y2));
	}
	else if (values.Consume(USTR("Arc")))
	{
		FLOAT x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
		if (!ReadValue(parser, values, x1) || !ReadValue(parser, values, y1) ||
			!ReadValue(parser, values, x2) || !ReadValue(parser, values, y2))
		{
			LogErrorF(this, USTR("%s: Arc has too few parameters"), GetShapeName(keyId));
			return false;
		}

		const FLOAT dx = x2 - x1;
		const FLOAT dy = y2 - y1;
		FLOAT xRadius = std::sqrtf(dx * dx + dy * dy) / 2.0f;
		FLOAT angle = 0.0f;
		bool sweep = true;
		bool size = true;
		bool open = true;

		ReadValueOrDefault(parser, values, xRadius);

		FLOAT yRadius = xRadius;
		ReadValueOrDefault(parser, values, yRadius);
		ReadValueOrDefault(parser, values, angle);
		ReadFlagOrDefault(parser, values, sweep);
		ReadFlagOrDefault(parser, values, size);
		ReadFlagOrDefault(parser, values, open);

		const auto sweepDirection = sweep ? Gfx::SweepDirection::Clockwise : Gfx::SweepDirection::CounterClockwise;
		const auto arcSize = size ? Gfx::ArcSize::Small : Gfx::ArcSize::Large;
		const auto figureEnd = open ? Gfx::FigureEnd::Open : Gfx::FigureEnd::Closed;
		auto shape = Gfx::Shape::Arc(x1, y1, x2, y2, xRadius, yRadius, angle, sweepDirection, arcSize, figureEnd);

		// Set the 'Fill Color' to transparent for open shapes.
		// This can be overridden if an actual 'Fill Color' is defined.
		if (open && shape) shape->SetFill(Gfx::Color{});

		return addShape(std::move(shape));
	}
	else if (values.Consume(USTR("Curve")))
	{
		FLOAT x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f, cx1 = 0.0f, cy1 = 0.0f;
		if (!ReadValue(parser, values, x1) || !ReadValue(parser, values, y1) ||
			!ReadValue(parser, values, x2) || !ReadValue(parser, values, y2) ||
			!ReadValue(parser, values, cx1) || !ReadValue(parser, values, cy1))
		{
			LogErrorF(this, USTR("%s: Curve has too few parameters"), GetShapeName(keyId));
			return false;
		}

		bool open = true;

		auto addCurve = [&](std::optional<Gfx::Shape> shape) -> bool
		{
			// Set the 'Fill Color' to transparent for open shapes.
			// This can be overridden if an actual 'Fill Color' is defined.
			if (open && shape) shape->SetFill(Gfx::Color{});

			return addShape(std::move(shape));
		};

		// A 7th value is the figure end of a quadratic curve, unless an 8th follows it, in which
		// case the two are the second control point of a cubic curve.
		const auto controlPoint = ConsumeValue(values);
		if (!controlPoint)
		{
			return addCurve(Gfx::Shape::QuadraticCurve(x1, y1, x2, y2, cx1, cy1, Gfx::FigureEnd::Open));
		}

		FLOAT cy2 = 0.0f;
		if (!ReadValue(parser, values, cy2))
		{
			open = parser.ParseInt(*controlPoint, 0) == 0;
			return addCurve(Gfx::Shape::QuadraticCurve(x1, y1, x2, y2, cx1, cy1,
				open ? Gfx::FigureEnd::Open : Gfx::FigureEnd::Closed));
		}

		const FLOAT cx2 = (FLOAT)parser.ParseDouble(*controlPoint, 0.0);
		ReadFlag(parser, values, open);

		return addCurve(Gfx::Shape::Curve(x1, y1, x2, y2, cx1, cy1, cx2, cy2,
			open ? Gfx::FigureEnd::Open : Gfx::FigureEnd::Closed));
	}
	else if (values.Consume(USTR("Path1")))
	{
		values.ConsumeWhitespace();
		auto opt = ReadShapeOption(reader, UString(values.Remaining()));
		if (opt.empty() || !ParsePath(parser, opt, Gfx::FillMode::Winding, keyId))
		{
			LogErrorF(this, USTR("%s: Path shape has invalid parameters: %s"), GetShapeName(keyId), opt.c_str());
			return false;
		}

		return true;
	}
	else if (values.Consume(USTR("Path")))
	{
		values.ConsumeWhitespace();
		auto opt = ReadShapeOption(reader, UString(values.Remaining()));
		if (opt.empty() || !ParsePath(parser, opt, Gfx::FillMode::Alternate, keyId))
		{
			LogErrorF(this, USTR("%s: Path shape has invalid parameters: %s"), GetShapeName(keyId), opt.c_str());
			return false;
		}

		return true;
	}
	else if (values.Consume(USTR("Combine")))
	{
		// Reserve this position until combined shapes are processed.
		auto shape = Gfx::Shape::None();
		shape.SetCombined();
		isCombined = true;
		return addShape(std::move(shape));
	}

	LogErrorF(this, USTR("%s: Invalid shape: %s"), GetShapeName(keyId), UString(definition).c_str());
	return false;
}

bool MeterShape::CreateCombinedShape(ConfigParser& parser, size_t shapeId, UString& options)
{
	auto showError = [&shapeId, this](const WCHAR* description, UStringView error) -> void
	{
		UString key = USTR("Shape");
		key += ToUString(shapeId + 1);
		LogErrorF(this, USTR("%s %s \"%s\""), key.c_str(), description, UString(error).c_str());
	};

	StringParser combine(options);
	StringParser parent(ConsumeOption(combine));
	parent.Consume(USTR("Combine"));  // Matched when the shape was created

	parent.ConsumeWhitespace();
	if (parent.IsConsumed())
	{
		UString key = USTR("Shape");
		key += ToUString(shapeId + 1);
		LogErrorF(this, USTR("%s definition contains no shape identifiers"), key.c_str());
		return false;
	}

	if (!parent.Consume(USTR("Shape")))
	{
		showError(USTR("defintion contains invalid shape identifier: "), parent.Remaining());
		return false;
	}

	parent.ConsumeWhitespace();
	const UString parentName(parent.Remaining());
	const size_t parentId = ReadShapeId(parent);
	if (parentId == shapeId)
	{
		// Cannot use myself as a parent shape
		showError(USTR("cannot combine with: Shape"), parentName);
		return false;
	}

	if (parentId >= m_Shapes.size())
	{
		showError(USTR("definition contains invalid shape reference: Shape"), parentName);
		return false;
	}

	m_Shapes[shapeId] = Gfx::Shape(m_Shapes[parentId]);
	m_Shapes[shapeId].SetCombined(false);

	m_Shapes[parentId].SetCombined();

	// Bake the parent shape's transform into the copied geometry.
	m_Shapes[shapeId].CombineWith(nullptr, Gfx::CombineMode::Union);

	while (!combine.IsConsumed())
	{
		StringParser option(ConsumeOption(combine));
		if (option.IsConsumed()) continue;

		Gfx::CombineMode mode;
		if (option.Consume(USTR("Union"))) mode = Gfx::CombineMode::Union;
		else if (option.Consume(USTR("Xor"))) mode = Gfx::CombineMode::Xor;
		else if (option.Consume(USTR("Intersect"))) mode = Gfx::CombineMode::Intersect;
		else if (option.Consume(USTR("Exclude"))) mode = Gfx::CombineMode::Exclude;
		else
		{
			if (ParseTransformModifers(parser, m_Shapes[shapeId], option, shapeId)) continue;

			showError(USTR("definition contains invalid combine: "), option.Remaining());
			return false;
		}

		option.Consume(USTR("Shape"), StringParser::SkipWhitespace);
		option.ConsumeWhitespace();

		const UString name(option.Remaining());
		const size_t id = ReadShapeId(option);
		if (id == shapeId)
		{
			// Cannot combine with myself
			showError(USTR("cannot combine with: Shape"), name);
			return false;
		}

		if (id >= m_Shapes.size())
		{
			showError(USTR("defintion contains invalid shape identifier: Shape"), name);
			return false;
		}

		m_Shapes[id].SetCombined();

		if (!m_Shapes[shapeId].CombineWith(&m_Shapes[id], mode))
		{
			showError(USTR("could not combine with: Shape"), name);
			return false;
		}
	}

	m_Shapes[shapeId].ValidateTransforms();
	return true;
}

void MeterShape::ParseModifiers(Gfx::Shape& shape, StringParser& modifiers, ConfigParser& parser, ConfigParser::OptionReader& reader, bool recursive, size_t shapeId)
{
	auto parseCap = [this, shapeId](StringParser& cap) -> Gfx::CapStyle
	{
		if (cap.Consume(USTR("Flat"), StringParser::SkipWhitespace)) return Gfx::CapStyle::Flat;
		else if (cap.Consume(USTR("Square"), StringParser::SkipWhitespace)) return Gfx::CapStyle::Square;
		else if (cap.Consume(USTR("Round"), StringParser::SkipWhitespace)) return Gfx::CapStyle::Round;
		else if (cap.Consume(USTR("Triangle"), StringParser::SkipWhitespace)) return Gfx::CapStyle::Triangle;
		else
		{
			const UString style(cap.ConsumeRest(StringParser::SkipWhitespace));
			if (!style.empty()) LogErrorF(this, USTR("%s: Invalid cap style: %s"), GetShapeName(shapeId), style.c_str());
			return Gfx::CapStyle::Flat;
		}
	};

	// The rest of the modifier names the option holding the gradient.
	auto parseGradient = [&](StringParser& option, Gfx::BrushType type, const WCHAR* name, bool altGamma, bool isStroke) -> void
	{
		auto opt = ReadShapeOption(reader, UString(option.ConsumeRest(StringParser::SkipWhitespace)));
		if (opt.empty() || !ParseGradient(shape, parser, type, opt, altGamma, isStroke))
		{
			LogErrorF(this, USTR("%s: %s has invalid parameters: %s"), GetShapeName(shapeId), name, opt.c_str());
		}
	};

	while (!modifiers.IsConsumed())
	{
		StringParser option(ConsumeOption(modifiers));
		if (option.IsConsumed()) continue;

		if (option.Consume(USTR("Fill")))
		{
			if (option.Consume(USTR("Color"), StringParser::SkipWhitespace))
			{
				shape.SetFill(parser.ParseColor(option.ConsumeRest(StringParser::SkipWhitespace)));
			}
			else if (option.Consume(USTR("LinearGradient1"), StringParser::SkipWhitespace))
			{
				parseGradient(option, Gfx::BrushType::LinearGradient, USTR("LinearGradient1"), true, false);
			}
			else if (option.Consume(USTR("LinearGradient"), StringParser::SkipWhitespace))
			{
				parseGradient(option, Gfx::BrushType::LinearGradient, USTR("LinearGradient"), false, false);
			}
			else if (option.Consume(USTR("RadialGradient1"), StringParser::SkipWhitespace))
			{
				parseGradient(option, Gfx::BrushType::RadialGradient, USTR("RadialGradient1"), true, false);
			}
			else if (option.Consume(USTR("RadialGradient"), StringParser::SkipWhitespace))
			{
				parseGradient(option, Gfx::BrushType::RadialGradient, USTR("RadialGradient"), false, false);
			}
			else if (option.Consume(L"ConicGradient1", StringParser::SkipWhitespace))
			{
				parseGradient(option, Gfx::BrushType::ConicGradient, L"ConicGradient1", true, false);
			}
			else if (option.Consume(L"ConicGradient", StringParser::SkipWhitespace))
			{
				parseGradient(option, Gfx::BrushType::ConicGradient, L"ConicGradient", false, false);
			}
			else
			{
				LogErrorF(this, USTR("%s: Fill has invalid parameters: %s"), GetShapeName(shapeId),
					UString(option.ConsumeRest(StringParser::SkipWhitespace)).c_str());
			}
		}
		else if (option.Consume(USTR("StrokeWidth")))
		{
			FLOAT width = 0.0f;
			ReadValue(parser, option, width);
			if (width < 0.0f)
			{
				LogWarningF(this, USTR("%s: StrokeWidth must not be negative"), GetShapeName(shapeId));
				width = 0.0f;
			}

			shape.SetStrokeWidth(width);
		}
		else if (option.Consume(USTR("StrokeStartCap")))
		{
			shape.GetStrokeProperties().startCap = parseCap(option);
		}
		else if (option.Consume(USTR("StrokeEndCap")))
		{
			shape.GetStrokeProperties().endCap = parseCap(option);
		}
		else if (option.Consume(USTR("StrokeDashCap")))
		{
			shape.GetStrokeProperties().dashCap = parseCap(option);
		}
		else if (option.Consume(USTR("StrokeLineJoin")))
		{
			const auto style = ConsumeValue(option);
			if (!style)
			{
				LogWarningF(this, USTR("%s: StrokeLineJoin has too few parameters"), GetShapeName(shapeId));
				continue;
			}

			Gfx::LineJoin join = Gfx::LineJoin::Miter;
			StringParser joinStyle(*style);
			if (joinStyle.ConsumeRest(USTR("Miter"))) join = Gfx::LineJoin::Miter;
			else if (joinStyle.ConsumeRest(USTR("Bevel"))) join = Gfx::LineJoin::Bevel;
			else if (joinStyle.ConsumeRest(USTR("Round"))) join = Gfx::LineJoin::Round;
			else if (joinStyle.ConsumeRest(USTR("MiterOrBevel"))) join = Gfx::LineJoin::MiterOrBevel;
			else
			{
				LogWarningF(this, USTR("%s: Invalid line join style: %s"), GetShapeName(shapeId), UString(*style).c_str());
			}

			FLOAT limit = 10.0f;
			ReadValue(parser, option, limit, 10.0);
			if (limit < 0.0f)
			{
				LogWarningF(this, USTR("%s: Miter limit must be positive"), GetShapeName(shapeId));
				limit = 10.0f;
			}

			auto& properties = shape.GetStrokeProperties();
			properties.lineJoin = join;
			properties.miterLimit = limit;
		}
		else if (option.Consume(USTR("StrokeDashes")))
		{
			std::vector<FLOAT> dashes;
			while (const auto dash = ConsumeValue(option))
			{
				dashes.emplace_back((FLOAT)parser.ParseDouble(*dash, 0.0));
			}

			shape.SetStrokeDashes(dashes);
		}
		else if (option.Consume(USTR("StrokeDashOffset")))
		{
			const UString modifier(option.ConsumeRest(StringParser::SkipWhitespace));
			FLOAT dashOffset = (FLOAT)parser.ParseDouble(modifier, 0.0);
			if (dashOffset < 0.0f)
			{
				LogWarningF(this, USTR("%s: Invalid stroke dash offset: %s"), GetShapeName(shapeId), modifier.c_str());
				dashOffset = 0.0f;
			}

			shape.GetStrokeProperties().dashOffset = dashOffset;
		}
		else if (option.Consume(USTR("Stroke")))
		{
			if (option.Consume(USTR("Color"), StringParser::SkipWhitespace))
			{
				shape.SetStrokeFill(parser.ParseColor(option.ConsumeRest(StringParser::SkipWhitespace)));
			}
			else if (option.Consume(USTR("LinearGradient1"), StringParser::SkipWhitespace))
			{
				parseGradient(option, Gfx::BrushType::LinearGradient, USTR("LinearGradient1"), true, true);
			}
			else if (option.Consume(USTR("LinearGradient"), StringParser::SkipWhitespace))
			{
				parseGradient(option, Gfx::BrushType::LinearGradient, USTR("LinearGradient"), false, true);
			}
			else if (option.Consume(USTR("RadialGradient1"), StringParser::SkipWhitespace))
			{
				parseGradient(option, Gfx::BrushType::RadialGradient, USTR("RadialGradient1"), true, true);
			}
			else if (option.Consume(USTR("RadialGradient"), StringParser::SkipWhitespace))
			{
				parseGradient(option, Gfx::BrushType::RadialGradient, USTR("RadialGradient"), false, true);
			}
			else if (option.Consume(L"ConicGradient1", StringParser::SkipWhitespace))
			{
				parseGradient(option, Gfx::BrushType::ConicGradient, L"ConicGradient1", true, true);
			}
			else if (option.Consume(L"ConicGradient", StringParser::SkipWhitespace))
			{
				parseGradient(option, Gfx::BrushType::ConicGradient, L"ConicGradient", false, true);
			}
			else
			{
				LogErrorF(this, USTR("%s: Stroke has invalid parameters: %s"), GetShapeName(shapeId),
					UString(option.ConsumeRest(StringParser::SkipWhitespace)).c_str());
			}
		}
		else if (option.Consume(USTR("Extend")))
		{
			if (recursive)
			{
				LogNoticeF(this, USTR("%s: Extend cannot be used recursively"), GetShapeName(shapeId));
				continue;
			}

			while (const auto extend = ConsumeValue(option))
			{
				if (extend->empty()) continue;

				UString key = ReadShapeOption(reader, UString(*extend));
				if (!key.empty())
				{
					StringParser extendedModifiers(key);
					ParseModifiers(shape, extendedModifiers, parser, reader, true, shapeId);
				}
			}
		}
		else if (!ParseTransformModifers(parser, shape, option, shapeId))
		{
			LogErrorF(this, USTR("%s: Invalid shape modifier: %s"), GetShapeName(shapeId),
				UString(option.ConsumeRest(StringParser::SkipWhitespace)).c_str());
		}
	}

	if (!recursive)
	{
		shape.CreateStrokeStyle();
		shape.ValidateTransforms();
	}
}

bool MeterShape::ParseTransformModifers(ConfigParser& parser, Gfx::Shape& shape, StringParser& transform, size_t shapeId)
{
	if (transform.Consume(USTR("Offset")))
	{
		FLOAT x = 0.0f;
		FLOAT y = 0.0f;
		if (ReadValue(parser, transform, x) && ReadValue(parser, transform, y))
		{
			shape.SetOffset(x, y);
		}
		else
		{
			LogWarningF(this, USTR("%s: Offset has too few parameters"), GetShapeName(shapeId));
		}

		return true;
	}
	else if (transform.Consume(USTR("Rotate")))
	{
		FLOAT rotation = 0.0f;
		if (ReadValue(parser, transform, rotation))
		{
			FLOAT anchorX = 0.0f;
			FLOAT anchorY = 0.0f;
			const bool anchorDefined = ReadValuePair(parser, transform, anchorX, anchorY);

			shape.SetRotation(rotation, anchorX, anchorY, anchorDefined);
		}
		else
		{
			LogWarningF(this, USTR("%s: Rotate has too few parameters"), GetShapeName(shapeId));
		}

		return true;
	}
	else if (transform.Consume(USTR("Scale")))
	{
		FLOAT scaleX = 1.0f;
		FLOAT scaleY = 1.0f;
		if (ReadValue(parser, transform, scaleX, 1.0) && ReadValue(parser, transform, scaleY, 1.0))
		{
			FLOAT anchorX = 0.0f;
			FLOAT anchorY = 0.0f;
			const bool anchorDefined = ReadValuePair(parser, transform, anchorX, anchorY);

			shape.SetScale(scaleX, scaleY, anchorX, anchorY, anchorDefined);
		}
		else
		{
			LogWarningF(this, USTR("%s: Scale has too few parameters"), GetShapeName(shapeId));
		}

		return true;
	}
	else if (transform.Consume(USTR("Skew")))
	{
		FLOAT skewX = 1.0f;
		FLOAT skewY = 1.0f;
		if (ReadValue(parser, transform, skewX, 1.0) && ReadValue(parser, transform, skewY, 1.0))
		{
			FLOAT anchorX = 0.0f;
			FLOAT anchorY = 0.0f;
			const bool anchorDefined = ReadValuePair(parser, transform, anchorX, anchorY);

			shape.SetSkew(skewX, skewY, anchorX, anchorY, anchorDefined);
		}
		else
		{
			LogWarningF(this, USTR("%s: Skew has too few parameters"), GetShapeName(shapeId));
		}

		return true;
	}
	else if (transform.Consume(USTR("TransformOrder")))
	{
		// Note that the type is deliberately not reset for each value, so an invalid type after a
		// valid one repeats the previous type.
		Gfx::TransformType type = Gfx::TransformType::Invalid;
		bool ordered = false;

		while (const auto value = ConsumeValue(transform))
		{
			if (value->empty()) continue;

			if (!ordered)
			{
				shape.ResetTransformOrder();
				ordered = true;
			}

			StringParser transformType(*value);
			if (transformType.Consume(USTR("Rotate"))) type = Gfx::TransformType::Rotate;
			else if (transformType.Consume(USTR("Scale"))) type = Gfx::TransformType::Scale;
			else if (transformType.Consume(USTR("Skew"))) type = Gfx::TransformType::Skew;
			else if (transformType.Consume(USTR("Offset"))) type = Gfx::TransformType::Offset;

			if (type == Gfx::TransformType::Invalid) LogWarningF(this, USTR("%s: Invalid transform type: %s"), GetShapeName(shapeId), UString(*value).c_str());
			else if (!shape.AddToTransformOrder(type)) LogWarningF(this, USTR("%s: TransformOrder cannot have duplicates"), GetShapeName(shapeId));
		}

		if (!ordered) LogWarningF(this, USTR("%s: TransformOrder has too few parameters"), GetShapeName(shapeId));

		return true;
	}

	return false;
}

bool MeterShape::ParseGradient(Gfx::Shape& shape, ConfigParser& parser, Gfx::BrushType type, UStringView options, bool altGamma, bool isStroke)
{
	StringParser params(options);
	const auto descriptor = ConsumeValue(params, USTR('|'));
	if (!descriptor) return false;

	// The descriptor must be followed by at least one gradient stop.
	params.ConsumeWhitespace();
	if (params.IsConsumed()) return false;

	auto parseGradientStops = [&]() -> std::vector<Gfx::GradientStop>
	{
		std::vector<Gfx::GradientStop> stops;
		while (const auto param = ConsumeValue(params, USTR('|')))
		{
			StringParser values(*param);
			const auto color = ConsumeValue(values, USTR(';'));
			const auto position = ConsumeValue(values, USTR(';'));
			if (color && position && !ConsumeValue(values, USTR(';')))
			{
				const auto parsedColor = parser.ParseColor(*color);
				stops.push_back({ (float)parser.ParseDouble(*position, 0.0),
					{ parsedColor.r, parsedColor.g, parsedColor.b, parsedColor.a } });
			}
			else
			{
				stops.push_back({ 0.0f, {} });
			}
		}

		if (stops.size() == 1)
		{
			stops.push_back({ stops.front().position < 0.5f ? 1.0f : 0.0f, {} });
		}

		return stops;
	};

	switch (type)
	{
	case Gfx::BrushType::LinearGradient:
		{
			const FLOAT angle = (FLOAT)fmod((360.0 + fmod(parser.ParseDouble(*descriptor, 0.0), 360.0)), 360.0);
			auto stops = parseGradientStops();

			if (isStroke)
			{
				shape.SetStrokeFill(angle, std::move(stops), altGamma);
				return true;
			}

			shape.SetFill(angle, std::move(stops), altGamma);
			return true;
		}

	case Gfx::BrushType::RadialGradient:
		{
			StringParser radial(*descriptor);

			FLOAT centerX = 0.0f;
			FLOAT centerY = 0.0f;
			if (!ReadValuePair(parser, radial, centerX, centerY)) break;

			FLOAT offsetX = FLT_MAX;
			FLOAT offsetY = FLT_MAX;
			FLOAT radiusX = FLT_MAX;
			FLOAT radiusY = FLT_MAX;
			ReadValuePair(parser, radial, offsetX, offsetY);
			ReadValuePair(parser, radial, radiusX, radiusY);

			auto stops = parseGradientStops();

			if (isStroke)
			{
				shape.SetStrokeFill(
					Gfx::Point(offsetX, offsetY),
					Gfx::Point(centerX, centerY),
					Gfx::Point(radiusX, radiusY),
					std::move(stops),
					altGamma);

				return true;
			}

			shape.SetFill(
				Gfx::Point(offsetX, offsetY),
				Gfx::Point(centerX, centerY),
				Gfx::Point(radiusX, radiusY),
				std::move(stops),
				altGamma);

			return true;
		}
	case Gfx::BrushType::ConicGradient:
	{
		StringParser conic(*descriptor);

		FLOAT centerX = 0.0f;
		FLOAT centerY = 0.0f;
		ReadValuePair(parser, conic, centerX, centerY);

		FLOAT angle = 0.0f;
		if (!conic.IsConsumed())
		{
			ReadValue(parser, conic, angle);
		}

		auto stops = parseGradientStops();

		if (isStroke)
		{
			shape.SetStrokeFill(
				D2D1::Point2F(centerX, centerY),
				angle,
				std::move(stops),
				altGamma);

			return true;
		}

		shape.SetFill(
			D2D1::Point2F(centerX, centerY),
			angle,
			std::move(stops),
			altGamma);

		return true;
	}
	}

	return false;
}

bool MeterShape::ParsePath(ConfigParser& parser, UStringView options, Gfx::FillMode fillMode, size_t shapeId)
{
	StringParser params(options);
	const auto start = ConsumeValue(params, USTR('|'));
	if (!start) return false;

	// Must have a starting point and at least 1 segment
	params.ConsumeWhitespace();
	if (params.IsConsumed()) return false;

	// Parse starting point of shape
	StringParser startPoint(*start);
	FLOAT startX = 0.0f;
	FLOAT startY = 0.0f;
	if (!ReadValuePair(parser, startPoint, startX, startY)) return false;

	auto shape = Gfx::Shape::Path(startX, startY, fillMode);
	if (!shape) return false;

	bool error = false;
	bool open = true;
	bool setNoStroke = false;
	bool setRoundJoin = false;
	Gfx::Point currentPoint = Gfx::Point(startX, startY);

	while (const auto param = ConsumeValue(params, USTR('|')))
	{
		StringParser type(*param);
		if (type.Consume(USTR("LineTo")))
		{
			FLOAT x = 0.0f;
			FLOAT y = 0.0f;
			if (!ReadValuePair(parser, type, x, y)) { error = true; break; }

			shape->AddPathLine(x, y);

			currentPoint = Gfx::Point(x, y);
		}
		else if (type.Consume(USTR("ArcTo")))
		{
			FLOAT x = 0.0f;
			FLOAT y = 0.0f;
			if (!ReadValuePair(parser, type, x, y)) { error = true; break; }

			const FLOAT dx = x - currentPoint.x;
			const FLOAT dy = y - currentPoint.y;
			FLOAT xRadius = std::sqrtf(dx * dx + dy * dy) / 2.0f;
			FLOAT angle = 0.0f;
			bool sweep = true;
			bool size = true;

			ReadValueOrDefault(parser, type, xRadius);

			FLOAT yRadius = xRadius;
			ReadValueOrDefault(parser, type, yRadius);
			ReadValueOrDefault(parser, type, angle);
			ReadFlagOrDefault(parser, type, sweep);
			ReadFlagOrDefault(parser, type, size);

			shape->AddPathArc(x, y, xRadius, yRadius, angle,
				sweep ? Gfx::SweepDirection::Clockwise : Gfx::SweepDirection::CounterClockwise,
				size ? Gfx::ArcSize::Small : Gfx::ArcSize::Large);

			currentPoint = Gfx::Point(x, y);
		}
		else if (type.Consume(USTR("CurveTo")))
		{
			FLOAT x = 0.0f;
			FLOAT y = 0.0f;
			FLOAT cx1 = 0.0f;
			FLOAT cy1 = 0.0f;
			if (!ReadValuePair(parser, type, x, y) || !ReadValuePair(parser, type, cx1, cy1))
			{
				error = true;
				break;
			}

			// A second control point makes the curve cubic instead of quadratic.
			FLOAT cx2 = 0.0f;
			FLOAT cy2 = 0.0f;
			if (ReadValuePair(parser, type, cx2, cy2))
			{
				shape->AddPathCubicCurve(x, y, cx1, cy1, cx2, cy2);
			}
			else
			{
				shape->AddPathQuadraticCurve(x, y, cx1, cy1);
			}

			currentPoint = Gfx::Point(x, y);
		}
		else if (type.Consume(USTR("SetNoStroke")))
		{
			setNoStroke = parser.ParseInt(type.ConsumeRest(StringParser::SkipWhitespace), 0) != 0;
			shape->SetPathSegmentFlags({ setNoStroke, setRoundJoin });
		}
		else if (type.Consume(USTR("SetRoundJoin")))
		{
			setRoundJoin = parser.ParseInt(type.ConsumeRest(StringParser::SkipWhitespace), 0) != 0;
			shape->SetPathSegmentFlags({ setNoStroke, setRoundJoin });
		}
		else if (type.Consume(USTR("ClosePath")))
		{
			open = parser.ParseInt(type.ConsumeRest(StringParser::SkipWhitespace), 0) == 0;
		}
		else
		{
			LogErrorF(this, USTR("%s: Invalid Path type: %s"), GetShapeName(shapeId), UString(*param).c_str());
			error = true;
			break;
		}
	}

	if (error) return false;

	shape->ClosePath(open ? Gfx::FigureEnd::Open : Gfx::FigureEnd::Closed);

	// Set the 'Fill Color' to transparent for open shapes.
	// This can be overridden if an actual 'Fill Color' is defined.
	if (open) shape->SetFill(Gfx::Color{});

	m_Shapes.emplace_back(std::move(*shape));

	return true;
}
