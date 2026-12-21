// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Shape.h"
#include <cfloat>

namespace Gfx {

void Shape::BrushData::CopyFrom(const BrushData& other)
{
	type = other.type;
	color = other.color;
	gradient.reset(other.gradient ? new GradientData(*other.gradient) : nullptr);
	Invalidate();
}

void Shape::StrokeData::CopyFrom(const StrokeData& other)
{
	fill.CopyFrom(other.fill);
	customDashes = other.customDashes;
	properties = other.properties;
	width = other.width;
}

Shape::Shape(const Shape& other) :
	PlatformShape(other),
	m_IsCombined(other.m_IsCombined),
	m_StrokeType(other.m_StrokeType),
	m_TransformModifiers(other.m_TransformModifiers ? new TransformModifiers(*other.m_TransformModifiers) : nullptr),
	m_StrokeData(other.m_StrokeData ? new StrokeData() : nullptr)
{
	m_Fill.CopyFrom(other.m_Fill);
	if (m_StrokeData)
	{
		m_StrokeData->CopyFrom(*other.m_StrokeData);

#ifdef _WIN32
		CreateStrokeStyle();
#endif  // _WIN32
	}
}

Shape::~Shape() = default;

void Shape::GradientData::GetRadialParameters(const Gfx::Rect& bounds, Gfx::Point& offset, Gfx::Point& center, Gfx::Point& radius) const
{
	offset = Gfx::Point(radialOffset.x == FLT_MAX ? 0.0f : radialOffset.x,
		radialOffset.y == FLT_MAX ? 0.0f : radialOffset.y);
	center = Gfx::Point((bounds.left + bounds.right) / 2.0f + radialCenter.x,
		(bounds.top + bounds.bottom) / 2.0f + radialCenter.y);
	radius = Gfx::Point(radialRadius.x == FLT_MAX ? (bounds.right - bounds.left) / 2.0f : radialRadius.x,
		radialRadius.y == FLT_MAX ? (bounds.bottom - bounds.top) / 2.0f : radialRadius.y);
}

Gfx::Point Shape::GetTransformAnchor(const Gfx::Rect& bounds, Gfx::Point anchor, bool defined)
{
	if (!defined)
	{
		anchor = Gfx::Point((bounds.right - bounds.left) / 2.0f, (bounds.bottom - bounds.top) / 2.0f);
	}

	return Gfx::Point(bounds.left + anchor.x, bounds.top + anchor.y);
}

Shape::GradientData& Shape::BrushData::GetGradientData()
{
	if (!gradient)
	{
		gradient.reset(new GradientData());
	}

	return *gradient;
}

Shape Shape::None()
{
	return Shape();
}

std::optional<Shape> Shape::Line(FLOAT x1, FLOAT y1, FLOAT x2, FLOAT y2)
{
	auto shape = Path(x1, y1, Gfx::FillMode::Alternate);
	if (!shape) return std::nullopt;
	shape->AddPathLine(x2, y2);
	shape->ClosePath(Gfx::FigureEnd::Open);
	return shape;
}

std::optional<Shape> Shape::Arc(FLOAT x1, FLOAT y1, FLOAT x2, FLOAT y2, FLOAT xRadius, FLOAT yRadius, FLOAT angle, Gfx::SweepDirection sweep, Gfx::ArcSize size, Gfx::FigureEnd ending)
{
	auto shape = Path(x1, y1, Gfx::FillMode::Alternate);
	if (!shape) return std::nullopt;
	shape->AddPathArc(x2, y2, xRadius, yRadius, angle, sweep, size);
	shape->ClosePath(ending);
	return shape;
}

std::optional<Shape> Shape::Curve(FLOAT x1, FLOAT y1, FLOAT x2, FLOAT y2, FLOAT cx1, FLOAT cy1, FLOAT cx2, FLOAT cy2, Gfx::FigureEnd ending)
{
	auto shape = Path(x1, y1, Gfx::FillMode::Alternate);
	if (!shape) return std::nullopt;
	shape->AddPathCubicCurve(x2, y2, cx1, cy1, cx2, cy2);
	shape->ClosePath(ending);
	return shape;
}

std::optional<Shape> Shape::QuadraticCurve(FLOAT x1, FLOAT y1, FLOAT x2, FLOAT y2, FLOAT cx, FLOAT cy, Gfx::FigureEnd ending)
{
	auto shape = Path(x1, y1, Gfx::FillMode::Alternate);
	if (!shape) return std::nullopt;
	shape->AddPathQuadraticCurve(x2, y2, cx, cy);
	shape->ClosePath(ending);
	return shape;
}

void Shape::InvalidateDeviceResources()
{
	m_Fill.Invalidate();
	if (m_StrokeData) m_StrokeData->fill.Invalidate();
}

void Shape::SetRotation(FLOAT rotation, FLOAT anchorX, FLOAT anchorY, bool anchorDefined)
{
	auto& modifiers = GetTransformModifiers();
	modifiers.rotation = rotation;

	modifiers.rotationAnchor.x = anchorX;
	modifiers.rotationAnchor.y = anchorY;
	modifiers.rotationAnchorDefined = anchorDefined;
}

void Shape::SetScale(FLOAT scaleX, FLOAT scaleY, FLOAT anchorX, FLOAT anchorY, bool anchorDefined)
{
	auto& modifiers = GetTransformModifiers();
	modifiers.scale.width = scaleX;
	modifiers.scale.height = scaleY;

	modifiers.scaleAnchor.x = anchorX;
	modifiers.scaleAnchor.y = anchorY;
	modifiers.scaleAnchorDefined = anchorDefined;
}

void Shape::SetSkew(FLOAT skewX, FLOAT skewY, FLOAT anchorX, FLOAT anchorY, bool anchorDefined)
{
	auto& modifiers = GetTransformModifiers();
	modifiers.skew.x = skewX;
	modifiers.skew.y = skewY;

	modifiers.skewAnchor.x = anchorX;
	modifiers.skewAnchor.y = anchorY;
	modifiers.skewAnchorDefined = anchorDefined;
}

void Shape::SetStrokeWidth(FLOAT strokeWidth)
{
	if (strokeWidth == 0.0f)
	{
		m_StrokeData.reset();
		m_StrokeType = StrokeType::Disabled;
		return;
	}

	auto& stroke = GetStrokeData();
	stroke.width = strokeWidth;
	m_StrokeType = StrokeType::Custom;
}

void Shape::BrushData::Set(const Gfx::Color& color)
{
	type = BrushType::Solid;
	this->color = color;
	gradient.reset();
	MarkChanged();
}

void Shape::BrushData::Set(FLOAT angle, Gfx::GradientStopCollection stops, bool altGamma)
{
	auto& gradient = GetGradientData();
	type = BrushType::LinearGradient;
	gradient.linearAngle = angle;
	gradient.stops = std::move(stops);
	gradient.altGamma = altGamma;
	MarkChanged();
}

void Shape::BrushData::Set(Gfx::Point offset, Gfx::Point center, Gfx::Point radius, Gfx::GradientStopCollection stops, bool altGamma)
{
	auto& gradient = GetGradientData();
	type = BrushType::RadialGradient;
	gradient.radialOffset = offset;
	gradient.radialCenter = center;
	gradient.radialRadius = radius;
	gradient.stops = std::move(stops);
	gradient.altGamma = altGamma;
	MarkChanged();
}

void Shape::SetFill(const Gfx::Color& color)
{
	m_Fill.Set(color);
}

void Shape::SetFill(FLOAT angle, Gfx::GradientStopCollection stops, bool altGamma)
{
	m_Fill.Set(angle, std::move(stops), altGamma);
}

void Shape::SetFill(Gfx::Point offset, Gfx::Point center, Gfx::Point radius, Gfx::GradientStopCollection stops, bool altGamma)
{
	m_Fill.Set(offset, center, radius, std::move(stops), altGamma);
}

void Shape::SetStrokeFill(const Gfx::Color& color)
{
	GetStrokeData().fill.Set(color);
}

void Shape::SetStrokeFill(FLOAT angle, Gfx::GradientStopCollection stops, bool altGamma)
{
	GetStrokeData().fill.Set(angle, std::move(stops), altGamma);
}

void Shape::SetStrokeFill(Gfx::Point offset, Gfx::Point center, Gfx::Point radius, Gfx::GradientStopCollection stops, bool altGamma)
{
	GetStrokeData().fill.Set(offset, center, radius, std::move(stops), altGamma);
}

void Shape::ResetTransformOrder()
{
	if (m_TransformModifiers) m_TransformModifiers->order.fill(TransformType::Invalid);
}

bool Shape::AddToTransformOrder(TransformType type)
{
	// Don't add if 'type' is a duplicate
	auto& order = GetTransformModifiers().order;
	for (const auto& t : order) if (t == type) return false;

	for (auto& t : order)
	{
		if (t == TransformType::Invalid)
		{
			t = type;
			return true;
		}
	}

	return false;
}

void Shape::ValidateTransforms()
{
	if (!m_TransformModifiers) return;

	// Add any missing transforms
	AddToTransformOrder(TransformType::Rotate);
	AddToTransformOrder(TransformType::Scale);
	AddToTransformOrder(TransformType::Skew);
	AddToTransformOrder(TransformType::Offset);
}

Shape::TransformModifiers& Shape::GetTransformModifiers()
{
	if (!m_TransformModifiers)
	{
		m_TransformModifiers.reset(new TransformModifiers());
	}

	return *m_TransformModifiers;
}

Shape::StrokeData& Shape::GetStrokeData()
{
	if (m_StrokeType == StrokeType::Default)
	{
		m_StrokeType = StrokeType::Custom;
	}

	if (!m_StrokeData)
	{
		m_StrokeData.reset(new StrokeData());
	}

	return *m_StrokeData;
}

FLOAT Shape::GetStrokeWidth() const
{
	switch (m_StrokeType)
	{
	case StrokeType::Disabled: return 0.0f;
	case StrokeType::Custom: return m_StrokeData->width;
	default: return 1.0f;
	}
}

}  // namespace Gfx
