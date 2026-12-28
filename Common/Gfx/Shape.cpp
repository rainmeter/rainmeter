// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "Util/D2DConvert.h"
#include "Shape.h"
#include "Canvas.h"
#include "Gfx/Util/D2DUtil.h"
#include <d2d1_3.h>
#include <algorithm>

namespace
{
	constexpr FLOAT CONIC_PI = 3.14159265358979323846f;
	constexpr FLOAT CONIC_TWO_PI = 2.0f * CONIC_PI;
	constexpr FLOAT CONIC_DEG_TO_RAD = CONIC_PI / 180.0f;
	constexpr FLOAT CONIC_BASE_SLICE_RAD = 1.0f * CONIC_DEG_TO_RAD;   // Minimum: 360 slices per full circle
	constexpr FLOAT CONIC_MIN_SLICE_RAD = 0.25f * CONIC_DEG_TO_RAD;   // Maximum cap: 1440 slices per full circle
	constexpr FLOAT CONIC_TARGET_ARC_PX = 1.5f;                       // Max outer arc length per slice in pixels

	inline FLOAT ConicToLinear(FLOAT c)
	{
		return (c <= 0.04045f) ? (c / 12.92f) : powf((c + 0.055f) / 1.055f, 2.4f);
	}

	inline FLOAT ConicToSRGB(FLOAT c)
	{
		c = std::clamp(c, 0.0f, 1.0f);
		return (c <= 0.0031308f) ? (12.92f * c) : (1.055f * powf(c, 1.0f / 2.4f) - 0.055f);
	}

	D2D1_COLOR_F InterpolateConicColor(const D2D1_COLOR_F& a, const D2D1_COLOR_F& b, FLOAT t, bool altGamma)
	{
		t = std::clamp(t, 0.0f, 1.0f);
		D2D1_COLOR_F out;
		out.a = a.a + (b.a - a.a) * t;

		if (altGamma)
		{
			FLOAT rA = ConicToLinear(a.r), gA = ConicToLinear(a.g), bA = ConicToLinear(a.b);
			FLOAT rB = ConicToLinear(b.r), gB = ConicToLinear(b.g), bB = ConicToLinear(b.b);
			out.r = ConicToSRGB(rA + (rB - rA) * t);
			out.g = ConicToSRGB(gA + (gB - gA) * t);
			out.b = ConicToSRGB(bA + (bB - bA) * t);
		}
		else
		{
			out.r = a.r + (b.r - a.r) * t;
			out.g = a.g + (b.g - a.g) * t;
			out.b = a.b + (b.b - a.b) * t;
		}
		return out;
	}

	D2D1_GRADIENT_MESH_PATCH CreateConicWedgePatch(
		const D2D1_POINT_2F& center,
		FLOAT radius,
		FLOAT theta0,
		FLOAT theta1,
		const D2D1_COLOR_F& color0,
		const D2D1_COLOR_F& color1)
	{
		D2D1_GRADIENT_MESH_PATCH patch = {};

		FLOAT dTheta = theta1 - theta0;
		FLOAT k = (4.0f / 3.0f) * tanf(dTheta * 0.25f);

		FLOAT cos0 = cosf(theta0), sin0 = sinf(theta0);
		FLOAT cos1 = cosf(theta1), sin1 = sinf(theta1);

		D2D1_POINT_2F u0 = { cos0, sin0 };
		D2D1_POINT_2F u1 = { cos0 - k * sin0, sin0 + k * cos0 };
		D2D1_POINT_2F u2 = { cos1 + k * sin1, sin1 - k * cos1 };
		D2D1_POINT_2F u3 = { cos1, sin1 };

		auto scalePoint = [&](const D2D1_POINT_2F& u, FLOAT r) -> D2D1_POINT_2F
			{
				return { center.x + u.x * r, center.y + u.y * r };
			};

		patch.point00 = center;
		patch.point01 = center;
		patch.point02 = center;
		patch.point03 = center;

		FLOAT r1 = radius * (1.0f / 3.0f);
		patch.point10 = scalePoint(u0, r1);
		patch.point11 = scalePoint(u1, r1);
		patch.point12 = scalePoint(u2, r1);
		patch.point13 = scalePoint(u3, r1);

		FLOAT r2 = radius * (2.0f / 3.0f);
		patch.point20 = scalePoint(u0, r2);
		patch.point21 = scalePoint(u1, r2);
		patch.point22 = scalePoint(u2, r2);
		patch.point23 = scalePoint(u3, r2);

		patch.point30 = scalePoint(u0, radius);
		patch.point31 = scalePoint(u1, radius);
		patch.point32 = scalePoint(u2, radius);
		patch.point33 = scalePoint(u3, radius);

		patch.color00 = color0;
		patch.color03 = color1;
		patch.color30 = color0;
		patch.color33 = color1;

		patch.topEdgeMode = D2D1_PATCH_EDGE_MODE_ALIASED;
		patch.leftEdgeMode = D2D1_PATCH_EDGE_MODE_ALIASED;
		patch.rightEdgeMode = D2D1_PATCH_EDGE_MODE_ALIASED;
		patch.bottomEdgeMode = D2D1_PATCH_EDGE_MODE_ALIASED;

		return patch;
	}
}
#include "Gfx/Util/Geometry.h"

namespace Gfx {

void Shape::BrushData::CopyFrom(const BrushData& other)
{
	type = other.type;
	color = other.color;
	gradient.reset(other.gradient ? new GradientData(*other.gradient) : nullptr);
	Invalidate();
}

Shape::GradientData& Shape::BrushData::GetGradientData()
{
	if (!gradient)
	{
		gradient.reset(new GradientData());
	}

	return *gradient;
}

void Shape::BrushData::Invalidate()
{
	brush.Reset();
	changed = true;
}

void Shape::StrokeData::CopyFrom(const StrokeData& other)
{
	fill.CopyFrom(other.fill);
	style.Reset();
	customDashes = other.customDashes;
	properties = other.properties;
	width = other.width;
}

Shape::Shape(const Shape& other) :
	m_IsCombined(other.m_IsCombined),
	m_StrokeType(other.m_StrokeType),
	m_TransformModifiers(other.m_TransformModifiers ? new TransformModifiers(*other.m_TransformModifiers) : nullptr),
	m_StrokeData(other.m_StrokeData ? new StrokeData() : nullptr),
	m_PathData(other.m_PathData ? new PathData(*other.m_PathData) : nullptr),
	m_Geometry(other.m_Geometry)
{
	m_Fill.CopyFrom(other.m_Fill);
	if (m_StrokeData)
	{
		m_StrokeData->CopyFrom(*other.m_StrokeData);
		CreateStrokeStyle();
	}
}

Shape::~Shape()
{
}

Shape Shape::None()
{
	return Shape();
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

void Shape::InvalidateDeviceResources()
{
	m_Fill.Invalidate();
	if (m_StrokeData) m_StrokeData->fill.Invalidate();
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

void Shape::SetFill(const Gfx::Color& color)
{
	m_Fill.Set(color);
}

void Shape::SetFill(FLOAT angle, std::vector<Gfx::GradientStop> stops, bool altGamma)
{
	m_Fill.Set(angle, std::move(stops), altGamma);
}

void Shape::SetFill(Gfx::Point offset, Gfx::Point center, Gfx::Point radius, std::vector<Gfx::GradientStop> stops, bool altGamma)
{
	m_Fill.Set(offset, center, radius, std::move(stops), altGamma);
}

void Shape::SetStrokeFill(const Gfx::Color& color)
{
	GetStrokeData().fill.Set(color);
}

void Shape::SetStrokeFill(FLOAT angle, std::vector<Gfx::GradientStop> stops, bool altGamma)
{
	GetStrokeData().fill.Set(angle, std::move(stops), altGamma);
}

void Shape::SetStrokeFill(Gfx::Point offset, Gfx::Point center, Gfx::Point radius, std::vector<Gfx::GradientStop> stops, bool altGamma)
{
	GetStrokeData().fill.Set(offset, center, radius, std::move(stops), altGamma);
}
void Shape::SetFill(D2D1_POINT_2F center, FLOAT angle, std::vector<D2D1_GRADIENT_STOP> stops, bool altGamma)
{
	m_Fill.Set(center, angle, std::move(stops), altGamma);
}

void Shape::SetStrokeFill(D2D1_POINT_2F center, FLOAT angle, std::vector<D2D1_GRADIENT_STOP> stops, bool altGamma)
{
	GetStrokeData().fill.Set(center, angle, std::move(stops), altGamma);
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

void Shape::BrushData::Set(const Gfx::Color& color)
{
	type = BrushType::Solid;
	this->color = color;
	gradient.reset();
	changed = true;
}

void Shape::BrushData::Set(FLOAT angle, std::vector<Gfx::GradientStop> stops, bool altGamma)
{
	auto& gradient = GetGradientData();
	type = BrushType::LinearGradient;
	gradient.linearAngle = angle;
	gradient.stops = std::move(stops);
	gradient.altGamma = altGamma;
	changed = true;
}

void Shape::BrushData::Set(Gfx::Point offset, Gfx::Point center, Gfx::Point radius, std::vector<Gfx::GradientStop> stops, bool altGamma)
{
	auto& gradient = GetGradientData();
	type = BrushType::RadialGradient;
	gradient.radialOffset = offset;
	gradient.radialCenter = center;
	gradient.radialRadius = radius;
	gradient.stops = std::move(stops);
	gradient.altGamma = altGamma;
	changed = true;
}
void Shape::BrushData::Set(D2D1_POINT_2F center, FLOAT angle,
	std::vector<D2D1_GRADIENT_STOP> stops, bool altGamma)
{
	auto& gradient = GetGradientData();
	type = BrushType::ConicGradient;
	gradient.conicCenter = center;
	gradient.conicAngle = angle;
	gradient.stops = std::move(stops);
	gradient.altGamma = altGamma;
	changed = true;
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
	
	case BrushType::ConicGradient:
	{
		CreateConicGradient(target, data);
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
void Shape::CreateConicGradient(ID2D1DeviceContext* target, BrushData& data)
{
	const auto& gradient = *data.gradient;
	if (gradient.stops.empty()) return;

	Microsoft::WRL::ComPtr<ID2D1DeviceContext2> dc2;
	if (FAILED(target->QueryInterface(IID_PPV_ARGS(&dc2)))) return;

	auto bounds = GetBounds(false);
	D2D1_POINT_2F center = D2D1::Point2F(
		(bounds.left + bounds.right) / 2.0f,
		(bounds.top + bounds.bottom) / 2.0f);

	center = Util::AddPoint2F(center, gradient.conicCenter);

	FLOAT dx1 = bounds.left - center.x;
	FLOAT dx2 = bounds.right - center.x;
	FLOAT dy1 = bounds.top - center.y;
	FLOAT dy2 = bounds.bottom - center.y;
	FLOAT radius = hypotf((std::max)(fabsf(dx1), fabsf(dx2)), (std::max)(fabsf(dy1), fabsf(dy2))) + 2.0f;
	if (radius <= 0.0f) return;

	std::vector<D2D1_GRADIENT_STOP> stops = gradient.stops;
	for (auto& s : stops)
	{
		s.position = std::clamp(s.position, 0.0f, 1.0f);
	}
	std::stable_sort(stops.begin(), stops.end(), [](const D2D1_GRADIENT_STOP& a, const D2D1_GRADIENT_STOP& b)
		{
			return a.position < b.position;
		});

	if (stops.front().position > 0.0f)
	{
		stops.insert(stops.begin(), { 0.0f, stops.front().color });
	}
	if (stops.back().position < 1.0f)
	{
		stops.push_back({ 1.0f, stops.back().color });
	}

	// Dynamically refine slice angle for large radii so outer arc length stays <= 1.5 px (at least 360 steps)
	FLOAT maxSliceRad = std::clamp(CONIC_TARGET_ARC_PX / radius, CONIC_MIN_SLICE_RAD, CONIC_BASE_SLICE_RAD);

	FLOAT baseAngle = gradient.conicAngle * CONIC_DEG_TO_RAD;
	std::vector<D2D1_GRADIENT_MESH_PATCH> patches;
	patches.reserve((size_t)ceilf(CONIC_TWO_PI / maxSliceRad));

	for (size_t i = 0; i + 1 < stops.size(); ++i)
	{
		FLOAT p0 = stops[i].position;
		FLOAT p1 = stops[i + 1].position;
		FLOAT spanPos = p1 - p0;
		if (spanPos <= 1e-6f) continue;

		FLOAT spanRad = spanPos * CONIC_TWO_PI;
		UINT32 subSlices = (std::max)(1u, (UINT32)ceilf(spanRad / maxSliceRad));

		for (UINT32 s = 0; s < subSlices; ++s)
		{
			FLOAT t0 = (FLOAT)s / (FLOAT)subSlices;
			FLOAT t1 = (FLOAT)(s + 1) / (FLOAT)subSlices;

			FLOAT theta0 = baseAngle + (p0 + spanPos * t0) * CONIC_TWO_PI;
			FLOAT theta1 = baseAngle + (p0 + spanPos * t1) * CONIC_TWO_PI;

			D2D1_COLOR_F c0 = InterpolateConicColor(stops[i].color, stops[i + 1].color, t0, gradient.altGamma);
			D2D1_COLOR_F c1 = InterpolateConicColor(stops[i].color, stops[i + 1].color, t1, gradient.altGamma);

			patches.push_back(CreateConicWedgePatch(center, radius, theta0, theta1, c0, c1));
		}
	}

	if (patches.empty()) return;

	Microsoft::WRL::ComPtr<ID2D1GradientMesh> gradientMesh;
	if (FAILED(dc2->CreateGradientMesh(patches.data(), (UINT32)patches.size(), gradientMesh.GetAddressOf()))) return;

	// Create an offscreen compatible render target (safe to draw into during an active BeginDraw)
	FLOAT size = ceilf(radius * 2.0f);
	Microsoft::WRL::ComPtr<ID2D1BitmapRenderTarget> compatTarget;
	if (FAILED(target->CreateCompatibleRenderTarget(D2D1::SizeF(size, size), compatTarget.GetAddressOf()))) return;

	Microsoft::WRL::ComPtr<ID2D1DeviceContext2> compatDc2;
	if (FAILED(compatTarget.As(&compatDc2))) return;

	// Shift mesh coordinates so (center.x - radius, center.y - radius) maps to (0, 0) in the offscreen bitmap
	FLOAT offsetX = radius - center.x;
	FLOAT offsetY = radius - center.y;

	compatDc2->BeginDraw();
	compatDc2->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
	compatDc2->SetTransform(D2D1::Matrix3x2F::Translation(offsetX, offsetY));
	compatDc2->DrawGradientMesh(gradientMesh.Get());
	if (FAILED(compatDc2->EndDraw())) return;

	Microsoft::WRL::ComPtr<ID2D1Bitmap> bitmap;
	if (FAILED(compatTarget->GetBitmap(bitmap.GetAddressOf()))) return;

	Microsoft::WRL::ComPtr<ID2D1BitmapBrush> bitmapBrush;
	D2D1_BITMAP_BRUSH_PROPERTIES brushProps = D2D1::BitmapBrushProperties(
		D2D1_EXTEND_MODE_CLAMP,
		D2D1_EXTEND_MODE_CLAMP,
		D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);

	D2D1_BRUSH_PROPERTIES baseProps = D2D1::BrushProperties(
		1.0f,
		D2D1::Matrix3x2F::Translation(center.x - radius, center.y - radius));

	if (SUCCEEDED(target->CreateBitmapBrush(bitmap.Get(), brushProps, baseProps, bitmapBrush.GetAddressOf())))
	{
		data.brush = std::move(bitmapBrush);
	}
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

Shape::PathData& Shape::GetPathData()
{
	if (!m_PathData)
	{
		m_PathData.reset(new PathData());
	}

	return *m_PathData;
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

ID2D1StrokeStyle1* Shape::GetStrokeStyle() const
{
	return m_StrokeType == StrokeType::Custom ? m_StrokeData->style.Get() : nullptr;
}

}  // namespace Gfx
