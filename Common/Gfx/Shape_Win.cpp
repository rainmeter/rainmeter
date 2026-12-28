// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Util/D2DConvert.h"
#include "Shape.h"
#include "Canvas.h"
#include "Gfx/Util/Geometry.h"

namespace Gfx {

PlatformShape::PlatformShape(const PlatformShape& other) :
	m_PathData(other.m_PathData ? new PathData(*other.m_PathData) : nullptr),
	m_Geometry(other.m_Geometry)
{
}

void Shape::BrushData::Invalidate()
{
	brush.Reset();
	changed = true;
}

std::optional<Shape> Shape::Rectangle(FLOAT x, FLOAT y, FLOAT width, FLOAT height)
{
	Shape shape;
	const D2D1_RECT_F rect = D2D1::RectF(x, y, x + width, y + height);
	HRESULT hr = Canvas::c_D2DFactory->CreateRectangleGeometry(rect, (ID2D1RectangleGeometry**)shape.m_Geometry.GetAddressOf());
	if (FAILED(hr)) return std::nullopt;
	return shape;
}

std::optional<Shape> Shape::RoundedRectangle(FLOAT x, FLOAT y, FLOAT width, FLOAT height, FLOAT xRadius, FLOAT yRadius)
{
	Shape shape;
	const D2D1_ROUNDED_RECT rect = { D2D1::RectF(x, y, x + width, y + height), xRadius, yRadius };
	HRESULT hr = Canvas::c_D2DFactory->CreateRoundedRectangleGeometry(
		rect, (ID2D1RoundedRectangleGeometry**)shape.m_Geometry.GetAddressOf());
	if (FAILED(hr)) return std::nullopt;
	return shape;
}

std::optional<Shape> Shape::Ellipse(FLOAT x, FLOAT y, FLOAT xRadius, FLOAT yRadius)
{
	Shape shape;
	const D2D1_ELLIPSE ellipse = D2D1::Ellipse(D2D1::Point2F(x, y), xRadius, yRadius);
	HRESULT hr = Canvas::c_D2DFactory->CreateEllipseGeometry(ellipse, (ID2D1EllipseGeometry**)shape.m_Geometry.GetAddressOf());
	if (FAILED(hr)) return std::nullopt;
	return shape;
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

std::optional<Shape> Shape::Path(FLOAT x, FLOAT y, Gfx::FillMode fillMode)
{
	Shape shape;
	auto& data = shape.GetPathData();
	HRESULT hr = Canvas::c_D2DFactory->CreatePathGeometry(data.path.GetAddressOf());
	if (FAILED(hr)) return std::nullopt;

	hr = data.path->Open(data.sink.GetAddressOf());
	if (FAILED(hr)) return std::nullopt;

	data.sink->SetFillMode((D2D1_FILL_MODE)fillMode);
	data.sink->BeginFigure(D2D1::Point2F(x, y), D2D1_FIGURE_BEGIN_FILLED);

	return shape;
}

void Shape::AddPathLine(FLOAT x, FLOAT y)
{
	if (m_PathData && m_PathData->path && m_PathData->sink) m_PathData->sink->AddLine(D2D1::Point2F(x, y));
}

void Shape::AddPathArc(FLOAT x, FLOAT y, FLOAT xRadius, FLOAT yRadius, FLOAT angle, Gfx::SweepDirection direction, Gfx::ArcSize arcSize)
{
	xRadius = xRadius < 0.0f ? 0.0f : xRadius;
	yRadius = yRadius < 0.0f ? 0.0f : yRadius;
	if (m_PathData && m_PathData->path && m_PathData->sink)
	{
		m_PathData->sink->AddArc(D2D1::ArcSegment(
			D2D1::Point2F(x, y), D2D1::SizeF(xRadius, yRadius), angle, (D2D1_SWEEP_DIRECTION)direction, (D2D1_ARC_SIZE)arcSize));
	}
}

void Shape::AddPathQuadraticCurve(FLOAT x, FLOAT y, FLOAT cx, FLOAT cy)
{
	if (m_PathData && m_PathData->path && m_PathData->sink)
	{
		m_PathData->sink->AddQuadraticBezier(
			D2D1::QuadraticBezierSegment(D2D1::Point2F(cx, cy), D2D1::Point2F(x, y)));
	}
}

void Shape::AddPathCubicCurve(FLOAT x, FLOAT y, FLOAT cx1, FLOAT cy1, FLOAT cx2, FLOAT cy2)
{
	if (m_PathData && m_PathData->path && m_PathData->sink)
	{
		m_PathData->sink->AddBezier(D2D1::BezierSegment(
			D2D1::Point2F(cx1, cy1), D2D1::Point2F(cx2, cy2), D2D1::Point2F(x, y)));
	}
}

void Shape::SetPathSegmentFlags(Gfx::PathSegment flags)
{
	if (!m_PathData || !m_PathData->path || !m_PathData->sink) return;

	D2D1_PATH_SEGMENT segment = D2D1_PATH_SEGMENT_NONE;
	if (flags.unstroked) segment |= D2D1_PATH_SEGMENT_FORCE_UNSTROKED;
	if (flags.roundJoin) segment |= D2D1_PATH_SEGMENT_FORCE_ROUND_LINE_JOIN;
	m_PathData->sink->SetSegmentFlags(segment);
}

void Shape::ClosePath(Gfx::FigureEnd ending)
{
	if (!m_PathData || !m_PathData->path || !m_PathData->sink) return;
	m_PathData->sink->EndFigure((D2D1_FIGURE_END)ending);
	m_PathData->sink->Close();
	m_Geometry = std::move(m_PathData->path);
	m_PathData.reset();
}

D2D1_MATRIX_3X2_F Shape::GetShapeMatrix() const
{
	D2D1_MATRIX_3X2_F matrix = D2D1::Matrix3x2F::Identity();
	if (!m_TransformModifiers) return matrix;

	const auto& modifiers = *m_TransformModifiers;

	D2D1_RECT_F bounds;
	HRESULT hr = m_Geometry->GetWidenedBounds(GetStrokeWidth(), nullptr, nullptr, &bounds);
	if (FAILED(hr)) return matrix;

	Gfx::Point point = Gfx::Point(bounds.left, bounds.top);

	// Use the center of the shape as the default anchor point for all transforms
	Gfx::Point center = Gfx::Point((bounds.right - bounds.left) / 2.0f, (bounds.bottom - bounds.top) / 2.0f);

	Gfx::Point rotationPoint = modifiers.rotationAnchorDefined ? modifiers.rotationAnchor : center;
	rotationPoint = Util::AddPoint2F(point, rotationPoint);

	Gfx::Point scalePoint = modifiers.scaleAnchorDefined ? modifiers.scaleAnchor : center;
	scalePoint = Util::AddPoint2F(point, scalePoint);

	Gfx::Point skewPoint = modifiers.skewAnchorDefined ? modifiers.skewAnchor : center;
	skewPoint = Util::AddPoint2F(point, skewPoint);

	for (const auto& type : modifiers.order)
	{
		switch (type)
		{
		case TransformType::Rotate:
			matrix = matrix * D2D1::Matrix3x2F::Rotation(modifiers.rotation, rotationPoint);
			break;

		case TransformType::Scale:
			matrix = matrix * D2D1::Matrix3x2F::Scale(modifiers.scale, scalePoint);
			break;

		case TransformType::Skew:
			matrix = matrix * D2D1::Matrix3x2F::Skew(modifiers.skew.x, modifiers.skew.y, skewPoint);
			break;

		case TransformType::Offset:
			matrix = matrix * D2D1::Matrix3x2F::Translation(modifiers.offset);
			break;
		}
	}

	return matrix;
}

Gfx::Rect Shape::GetBounds(bool useMatrix) const
{
	D2D1_RECT_F strokedBounds;
	D2D1_RECT_F fillBounds;
	D2D1_MATRIX_3X2_F matrix = useMatrix ? GetShapeMatrix() : D2D1::Matrix3x2F::Identity();

	HRESULT hr = m_Geometry->GetWidenedBounds(
		GetStrokeWidth(),
		GetStrokeStyle(),
		matrix,
		&strokedBounds);
	if (FAILED(hr)) return Gfx::Rect();

	hr = m_Geometry->GetBounds(matrix, &fillBounds);
	if (FAILED(hr)) return Gfx::Rect();

	// The 'Path' shape can have un-stroked segments, so we need to also
	// check the bounds of the fill to see which bounds are greater.
	if (fillBounds.left < strokedBounds.left) strokedBounds.left = fillBounds.left;
	if (fillBounds.top < strokedBounds.top) strokedBounds.top = fillBounds.top;
	if (fillBounds.right > strokedBounds.right) strokedBounds.right = fillBounds.right;
	if (fillBounds.bottom > strokedBounds.bottom) strokedBounds.bottom = fillBounds.bottom;

	return strokedBounds;
}

bool Shape::IsShapeDefined()
{
	return m_Geometry;
}

bool Shape::ContainsPoint(Gfx::Point point, const Gfx::Transform& transformationMatrix)
{
	const auto matrix = transformationMatrix.m_Matrix * GetShapeMatrix();

	BOOL contains = FALSE;
	HRESULT hr = m_Geometry->StrokeContainsPoint(
		point,
		GetStrokeWidth(),
		GetStrokeStyle(),
		matrix,
		&contains);
	if (SUCCEEDED(hr) && contains) return true;

	hr = m_Geometry->FillContainsPoint(point, matrix, &contains);
	if (SUCCEEDED(hr) && contains) return true;

	return false;
}

bool Shape::CombineWith(Shape* otherShape, Gfx::CombineMode mode)
{
	Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
	Microsoft::WRL::ComPtr<ID2D1PathGeometry> path;
	HRESULT hr = Canvas::c_D2DFactory->CreatePathGeometry(path.GetAddressOf());
	if (FAILED(hr)) return false;

	hr = path->Open(sink.GetAddressOf());
	if (FAILED(hr)) return false;

	if (otherShape)
	{
		hr = m_Geometry->CombineWithGeometry(
			otherShape->m_Geometry.Get(),
			(D2D1_COMBINE_MODE)mode,
			otherShape->GetShapeMatrix(),
			sink.Get());
		if (FAILED(hr)) return false;

		sink->Close();

		m_Geometry = std::move(path);

		return true;
	}

	static const D2D1_RECT_F rect = { 0.0f, 0.0f, 0.0f, 0.0f };
	Microsoft::WRL::ComPtr<ID2D1RectangleGeometry> emptyShape;
	hr = Canvas::c_D2DFactory->CreateRectangleGeometry(rect, emptyShape.GetAddressOf());
	if (FAILED(hr)) return false;

	hr = emptyShape->CombineWithGeometry(m_Geometry.Get(), (D2D1_COMBINE_MODE)mode, GetShapeMatrix(), sink.Get());

	sink->Close();

	if (FAILED(hr)) return false;

	m_Geometry = std::move(path);

	m_TransformModifiers.reset();

	return true;
}

void Shape::CreateStrokeStyle(Gfx::StrokeTransform transformType)
{
	if (m_StrokeType == StrokeType::Disabled) return;

	if (!m_StrokeData)
	{
		if (transformType == Gfx::StrokeTransform::Fixed) return;
		GetStrokeData();
	}

	auto& stroke = *m_StrokeData;
	const auto& style = stroke.properties;
	const D2D1_STROKE_STYLE_PROPERTIES1 properties = {
		(D2D1_CAP_STYLE)style.startCap, (D2D1_CAP_STYLE)style.endCap, (D2D1_CAP_STYLE)style.dashCap,
		(D2D1_LINE_JOIN)style.lineJoin, style.miterLimit,
		stroke.customDashes.empty() ? D2D1_DASH_STYLE_SOLID : D2D1_DASH_STYLE_CUSTOM,
		style.dashOffset, (D2D1_STROKE_TRANSFORM_TYPE)transformType
	};

	UINT32 dashCount = (UINT32)stroke.customDashes.size();
	HRESULT hr = Canvas::c_D2DFactory->CreateStrokeStyle(
		properties,
		stroke.customDashes.empty() ? nullptr : stroke.customDashes.data(),
		dashCount,
		stroke.style.ReleaseAndGetAddressOf());

	// If failed, make sure stroke is null
	if (FAILED(hr)) stroke.style = nullptr;
}

Microsoft::WRL::ComPtr<ID2D1Brush> Shape::GetFillBrush(ID2D1DeviceContext* target)
{
	return GetBrush(target, m_Fill);
}

Microsoft::WRL::ComPtr<ID2D1Brush> Shape::GetStrokeFillBrush(ID2D1DeviceContext* target)
{
	if (m_StrokeType == StrokeType::Disabled) return nullptr;
	return GetBrush(target, GetStrokeData().fill);
}

Microsoft::WRL::ComPtr<ID2D1Brush> Shape::GetBrush(ID2D1DeviceContext* target, BrushData& data)
{
	if (!data.changed) return data.brush;

	switch (data.type)
	{
	case BrushType::Solid:
		{
			CreateSolidBrush(target, data.brush, data.color);
		}
		break;

	case BrushType::LinearGradient:
	case BrushType::RadialGradient:
		{
			const auto& gradient = *data.gradient;
			const auto& stops = gradient.stops;
			if (stops.empty()) return nullptr;

			Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> collection;
			const HRESULT hr = target->CreateGradientStopCollection(
				stops.data(),
				(UINT32)stops.size(),
				gradient.altGamma ? D2D1_GAMMA_1_0 : D2D1_GAMMA_2_2,
				D2D1_EXTEND_MODE_CLAMP,
				collection.GetAddressOf());
			if (FAILED(hr)) return nullptr;

			if (data.type == BrushType::LinearGradient)
			{
				CreateLinearGradient(target, collection.Get(), data.brush, gradient.linearAngle);
			}
			else
			{
				CreateRadialGradient(target, collection.Get(), data);
			}
		}
		break;

	default:
		return nullptr;
	}

	data.changed = false;
	return data.brush;
}

void Shape::CreateSolidBrush(ID2D1DeviceContext* target, Microsoft::WRL::ComPtr<ID2D1Brush>& brush,
	const Gfx::Color& color)
{
	Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> solid;
	HRESULT hr = target->CreateSolidColorBrush(ToD2D(color), solid.GetAddressOf());

	if (SUCCEEDED(hr)) brush = std::move(solid);
}

void Shape::CreateLinearGradient(ID2D1DeviceContext* target, ID2D1GradientStopCollection* collection,
	Microsoft::WRL::ComPtr<ID2D1Brush>& brush, const FLOAT angle)
{
	auto bounds = GetBounds(false);
	Gfx::Point start = Util::FindEdgePoint(angle,
		bounds.left, bounds.top, bounds.right, bounds.bottom);
	Gfx::Point end = Util::FindEdgePoint(angle + 180.0f,
		bounds.left, bounds.top, bounds.right, bounds.bottom);

	Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> linear;
	HRESULT hr = target->CreateLinearGradientBrush(
		D2D1::LinearGradientBrushProperties(start, end),
		collection,
		linear.GetAddressOf());

	if (SUCCEEDED(hr)) brush = std::move(linear);
}

void Shape::CreateRadialGradient(
	ID2D1DeviceContext* target, ID2D1GradientStopCollection* collection, BrushData& data)
{
	const auto& gradient = *data.gradient;
	auto swapIfNotDefined = [](Gfx::Point& pt1, const Gfx::Point pt2) -> void
	{
		if (pt2.x != FLT_MAX) pt1.x = pt2.x;
		if (pt2.y != FLT_MAX) pt1.y = pt2.y;
	};

	auto bounds = GetBounds(false);
	Gfx::Point offset = Gfx::Point();
	Gfx::Point center = Gfx::Point(((bounds.left + bounds.right) / 2.0f), ((bounds.top + bounds.bottom) / 2.0f));
	Gfx::Point radius = Gfx::Point((bounds.right - bounds.left) / 2.0f, (bounds.bottom - bounds.top) / 2.0f);

	// Offset from actual center of shape
	center = Util::AddPoint2F(center, gradient.radialCenter);

	// Check if offset and radii are defined
	swapIfNotDefined(offset, gradient.radialOffset);
	swapIfNotDefined(radius, gradient.radialRadius);

	Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> radial;
	HRESULT hr = target->CreateRadialGradientBrush(
		D2D1::RadialGradientBrushProperties(
			center,
			offset,
			radius.x,
			radius.y),
		collection,
		radial.GetAddressOf());

	if (SUCCEEDED(hr)) data.brush = std::move(radial);
}

Shape::PathData& Shape::GetPathData()
{
	if (!m_PathData)
	{
		m_PathData.reset(new PathData());
	}

	return *m_PathData;
}

ID2D1StrokeStyle1* Shape::GetStrokeStyle() const
{
	return m_StrokeType == StrokeType::Custom ? m_StrokeData->style.Get() : nullptr;
}

}  // namespace Gfx
