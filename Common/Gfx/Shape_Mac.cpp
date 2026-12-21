// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "Shape.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace Gfx {

namespace {

CGLineCap ToCap(CapStyle cap)
{
	if (cap == CapStyle::Round) return kCGLineCapRound;
	if (cap == CapStyle::Square) return kCGLineCapSquare;

	return kCGLineCapButt;
}

CGLineJoin ToJoin(LineJoin join)
{
	if (join == LineJoin::Round) return kCGLineJoinRound;
	if (join == LineJoin::Bevel) return kCGLineJoinBevel;

	return kCGLineJoinMiter;
}

struct OpenFigure
{
	CGPoint start;
	CGPoint end;
	CGPoint startTangent{};
	CGPoint endTangent{};
};

CGPoint Difference(CGPoint a, CGPoint b)
{
	return CGPointMake(a.x - b.x, a.y - b.y);
}

bool HasDirection(CGPoint tangent)
{
	return tangent.x != 0 || tangent.y != 0;
}

// Find the endpoints and tangents needed to draw non-native stroke caps.
std::vector<OpenFigure> GetOpenFigures(CGPathRef path)
{
	struct Figures
	{
		std::vector<OpenFigure> open;
		OpenFigure current{};
		bool active = false;
		void Finish()
		{
			if (active && HasDirection(current.startTangent)) open.push_back(current);
			active = false;
		}
	} figures;

	CGPathApply(path, &figures, [](void* info, const CGPathElement* element)
	{
		auto& figures = *(Figures*)info;
		auto& current = figures.current;
		if (element->type == kCGPathElementMoveToPoint)
		{
			figures.Finish();
			current = { element->points[0], element->points[0] };
			figures.active = true;
			return;
		}

		if (element->type == kCGPathElementCloseSubpath)
		{
			figures.active = false;
			return;
		}

		if (!figures.active) return;

		const int count = element->type == kCGPathElementAddCurveToPoint ? 3 : element->type == kCGPathElementAddQuadCurveToPoint ? 2 : 1;
		const CGPoint end = element->points[count - 1];

		// Skip coincident control points when finding the endpoint tangents.
		if (!HasDirection(current.startTangent))
		{
			for (int i = 0; i < count; ++i)
			{
				const auto direction = Difference(element->points[i], current.end);
				if (!HasDirection(direction)) continue;

				current.startTangent = direction;
				break;
			}
		}

		for (int i = count - 2; i >= -1; --i)
		{
			const CGPoint previous = i >= 0 ? element->points[i] : current.end;
			const auto direction = Difference(end, previous);
			if (!HasDirection(direction)) continue;

			current.endTangent = direction;
			break;
		}

		current.end = end;
	});
	figures.Finish();
	return figures.open;
}

void AddCap(CGMutablePathRef path, CGPoint point, CGPoint tangent, float width, CapStyle cap)
{
	if (cap == CapStyle::Flat || !HasDirection(tangent)) return;

	const double radius = width / 2;
	const double length = std::hypot(tangent.x, tangent.y);
	const CGPoint unit = CGPointMake(tangent.x / length, tangent.y / length);
	const CGPoint side = CGPointMake(-unit.y * radius, unit.x * radius);
	const CGPoint a = CGPointMake(point.x + side.x, point.y + side.y);
	const CGPoint b = CGPointMake(point.x - side.x, point.y - side.y);
	CGPathMoveToPoint(path, nullptr, a.x, a.y);
	if (cap == CapStyle::Round)
	{
		const double angle = std::atan2(unit.y, unit.x);
		CGPathAddArc(path, nullptr, point.x, point.y, radius, angle + std::numbers::pi / 2, angle - std::numbers::pi / 2, true);
	}
	else if (cap == CapStyle::Triangle)
	{
		CGPathAddLineToPoint(path, nullptr, point.x + unit.x * radius, point.y + unit.y * radius);
		CGPathAddLineToPoint(path, nullptr, b.x, b.y);
	}
	else
	{
		CGPathAddLineToPoint(path, nullptr, a.x + unit.x * radius, a.y + unit.y * radius);
		CGPathAddLineToPoint(path, nullptr, b.x + unit.x * radius, b.y + unit.y * radius);
		CGPathAddLineToPoint(path, nullptr, b.x, b.y);
	}

	CGPathCloseSubpath(path);
}

// Convert endpoint arc parameters to a center and angles, as used by CGPath.
void AddArc(CGMutablePathRef path, CGPoint end, double rx, double ry, double rotation, SweepDirection sweep, ArcSize size)
{
	const CGPoint start = CGPathGetCurrentPoint(path);
	if (CGPointEqualToPoint(start, end)) return;
	if (rx <= 0 || ry <= 0)
	{
		CGPathAddLineToPoint(path, nullptr, end.x, end.y);
		return;
	}

	// Work in the ellipse's local coordinate system.
	const double phi = rotation * std::numbers::pi / 180.0;
	const double c = std::cos(phi);
	const double s = std::sin(phi);
	const double dx = (start.x - end.x) / 2;
	const double dy = (start.y - end.y) / 2;
	const double x = (c * dx + s * dy) / rx;
	const double y = (-s * dx + c * dy) / ry;

	// Enlarge the radii if the ellipse cannot reach both endpoints.
	const double scale = std::max(1.0, std::hypot(x, y));
	rx *= scale;
	ry *= scale;
	const double nx = x / scale;
	const double ny = y / scale;
	const double distance = nx * nx + ny * ny;
	if (distance <= 0) return;

	// Select the center that produces the requested arc size and direction.
	const bool clockwise = sweep == SweepDirection::Clockwise;
	const double sign = (size == ArcSize::Large) == clockwise ? -1 : 1;
	const double factor = sign * std::sqrt(std::max(0.0, (1 - distance) / distance));
	const double cx = factor * ny;
	const double cy = -factor * nx;
	const CGPoint center = { (start.x + end.x) / 2 + c * rx * cx - s * ry * cy, (start.y + end.y) / 2 + s * rx * cx + c * ry * cy };

	// Transform a unit circle into the rotated ellipse.
	const CGAffineTransform matrix = CGAffineTransformMake(c * rx, s * rx, -s * ry, c * ry, center.x, center.y);
	const double a = std::atan2(ny - cy, nx - cx);
	const double b = std::atan2(-ny - cy, -nx - cx);
	CGPathAddArc(path, &matrix, 0, 0, 1, a, b, !clockwise);
}

}  // namespace

PlatformShape::PlatformShape(const PlatformShape& other) :
	m_Geometry(nullptr, CGPathRelease),
	m_StrokePath(nullptr, CGPathRelease),
	m_FillMode(other.m_FillMode),
	m_StrokeTransform(other.m_StrokeTransform),
	m_Flags(other.m_Flags),
	m_PathStart(other.m_PathStart),
	m_BuildingPath(other.m_BuildingPath),
	m_HasUnstrokedSegments(other.m_HasUnstrokedSegments)
{
	if (other.m_Geometry)
	{
		m_Geometry.reset(m_BuildingPath ? CGPathCreateMutableCopy(other.m_Geometry.get()) : CGPathCreateCopy(other.m_Geometry.get()));
	}

	if (other.m_StrokePath)
	{
		m_StrokePath.reset(m_BuildingPath ? CGPathCreateMutableCopy(other.m_StrokePath.get()) : CGPathCreateCopy(other.m_StrokePath.get()));
	}
}

void Shape::BrushData::Invalidate()
{
}

std::optional<Shape> Shape::Rectangle(FLOAT x, FLOAT y, FLOAT width, FLOAT height)
{
	if (width < 0 || height < 0) return std::nullopt;

	Shape shape;
	shape.m_Geometry.reset(CGPathCreateWithRect(CGRectMake(x, y, width, height), nullptr));
	return shape;
}

std::optional<Shape> Shape::RoundedRectangle(FLOAT x, FLOAT y, FLOAT width, FLOAT height, FLOAT xRadius, FLOAT yRadius)
{
	if (width < 0 || height < 0 || xRadius < 0 || yRadius < 0) return std::nullopt;

	Shape shape;
	shape.m_Geometry.reset(CGPathCreateWithRoundedRect(CGRectMake(x, y, width, height), std::min(xRadius, width / 2), std::min(yRadius, height / 2), nullptr));
	return shape;
}

std::optional<Shape> Shape::Ellipse(FLOAT x, FLOAT y, FLOAT xRadius, FLOAT yRadius)
{
	if (xRadius < 0 || yRadius < 0) return std::nullopt;

	Shape shape;
	shape.m_Geometry.reset(CGPathCreateWithEllipseInRect(CGRectMake(x - xRadius, y - yRadius, 2 * xRadius, 2 * yRadius), nullptr));
	return shape;
}

std::optional<Shape> Shape::Path(FLOAT x, FLOAT y, Gfx::FillMode fillMode)
{
	Shape shape;
	shape.m_Geometry.reset(CGPathCreateMutable());

	// Keep a separate path for the stroke so segments can be left unstroked.
	shape.m_StrokePath.reset(CGPathCreateMutable());
	shape.m_BuildingPath = true;
	shape.m_FillMode = fillMode;
	shape.m_PathStart = CGPointMake(x, y);
	CGPathMoveToPoint((CGMutablePathRef)shape.m_Geometry.get(), nullptr, x, y);
	CGPathMoveToPoint((CGMutablePathRef)shape.m_StrokePath.get(), nullptr, x, y);
	return shape;
}

void Shape::AddPathLine(FLOAT x, FLOAT y)
{
	if (!m_BuildingPath) return;

	CGPathAddLineToPoint((CGMutablePathRef)m_Geometry.get(), nullptr, x, y);
	if (m_Flags.unstroked)
	{
		CGPathMoveToPoint((CGMutablePathRef)m_StrokePath.get(), nullptr, x, y);
	}
	else
	{
		CGPathAddLineToPoint((CGMutablePathRef)m_StrokePath.get(), nullptr, x, y);
	}
}

void Shape::AddPathArc(FLOAT x, FLOAT y, FLOAT rx, FLOAT ry, FLOAT angle, SweepDirection direction, ArcSize size)
{
	if (!m_BuildingPath) return;

	AddArc((CGMutablePathRef)m_Geometry.get(), CGPointMake(x, y), rx, ry, angle, direction, size);
	if (m_Flags.unstroked)
	{
		CGPathMoveToPoint((CGMutablePathRef)m_StrokePath.get(), nullptr, x, y);
	}
	else
	{
		AddArc((CGMutablePathRef)m_StrokePath.get(), CGPointMake(x, y), rx, ry, angle, direction, size);
	}
}

void Shape::AddPathQuadraticCurve(FLOAT x, FLOAT y, FLOAT cx, FLOAT cy)
{
	if (!m_BuildingPath) return;

	CGPathAddQuadCurveToPoint((CGMutablePathRef)m_Geometry.get(), nullptr, cx, cy, x, y);
	if (m_Flags.unstroked)
	{
		CGPathMoveToPoint((CGMutablePathRef)m_StrokePath.get(), nullptr, x, y);
	}
	else
	{
		CGPathAddQuadCurveToPoint((CGMutablePathRef)m_StrokePath.get(), nullptr, cx, cy, x, y);
	}
}

void Shape::AddPathCubicCurve(FLOAT x, FLOAT y, FLOAT cx1, FLOAT cy1, FLOAT cx2, FLOAT cy2)
{
	if (!m_BuildingPath) return;

	CGPathAddCurveToPoint((CGMutablePathRef)m_Geometry.get(), nullptr, cx1, cy1, cx2, cy2, x, y);
	if (m_Flags.unstroked)
	{
		CGPathMoveToPoint((CGMutablePathRef)m_StrokePath.get(), nullptr, x, y);
	}
	else
	{
		CGPathAddCurveToPoint((CGMutablePathRef)m_StrokePath.get(), nullptr, cx1, cy1, cx2, cy2, x, y);
	}
}

void Shape::SetPathSegmentFlags(Gfx::PathSegment flags)
{
	if (!m_BuildingPath) return;

	m_Flags = flags;
	m_HasUnstrokedSegments |= flags.unstroked;
	if (flags.roundJoin) GetStrokeProperties().lineJoin = LineJoin::Round;
}

void Shape::ClosePath(Gfx::FigureEnd ending)
{
	if (!m_BuildingPath) return;
	if (ending == FigureEnd::Closed)
	{
		CGPathCloseSubpath((CGMutablePathRef)m_Geometry.get());
		if (!m_HasUnstrokedSegments)
		{
			CGPathCloseSubpath((CGMutablePathRef)m_StrokePath.get());
		}
		else if (!m_Flags.unstroked)
		{
			CGPathAddLineToPoint((CGMutablePathRef)m_StrokePath.get(), nullptr, m_PathStart.x, m_PathStart.y);
		}
	}

	if (!m_HasUnstrokedSegments) m_StrokePath.reset();
	m_BuildingPath = false;
}

bool Shape::IsShapeDefined()
{
	return m_Geometry && !m_BuildingPath;
}

void Shape::CreateStrokeStyle(StrokeTransform transformType)
{
	m_StrokeTransform = transformType;
}

Shape::PathPtr Shape::CreateStrokePath(const CGAffineTransform* transform) const
{
	const float width = GetStrokeWidth();
	if (!m_Geometry || width <= 0) return { nullptr, CGPathRelease };

	const StrokeProperties properties = m_StrokeData ? m_StrokeData->properties : StrokeProperties{};
	CGPathRef path = m_StrokePath ? m_StrokePath.get() : m_Geometry.get();
	PathPtr dashed(nullptr, CGPathRelease);
	PathPtr transformed(nullptr, CGPathRelease);
	if (transform && m_StrokeTransform == StrokeTransform::Fixed)
	{
		transformed.reset(CGPathCreateCopyByTransformingPath(path, transform));
		path = transformed.get();
		transform = nullptr;
	}

	const bool hasDashes = m_StrokeData && !m_StrokeData->customDashes.empty();
	if (hasDashes)
	{
		// Rainmeter specifies dash lengths and offsets in multiples of the stroke width.
		std::vector<CGFloat> dashes;
		for (auto dash : m_StrokeData->customDashes) dashes.push_back(std::max(0.0f, dash) * width);
		if (std::any_of(dashes.begin(), dashes.end(), [](CGFloat value) { return value > 0; }))
		{
			dashed.reset(CGPathCreateCopyByDashingPath(path, nullptr, properties.dashOffset * width, dashes.data(), dashes.size()));
			if (dashed) path = dashed.get();
		}
	}

	const CapStyle startCap = hasDashes ? properties.dashCap : properties.startCap;
	const CapStyle endCap = hasDashes ? properties.dashCap : properties.endCap;

	// Core Graphics uses one cap style for both endpoints and has no triangle cap.
	const bool customCaps = startCap != endCap || startCap == CapStyle::Triangle;
	PathPtr result(CGPathCreateCopyByStrokingPath(path, nullptr, width, customCaps ? kCGLineCapButt : ToCap(startCap), ToJoin(properties.lineJoin), std::max(1.0f, properties.miterLimit)), CGPathRelease);
	if (result && customCaps)
	{
		CGMutablePathRef outline = CGPathCreateMutableCopy(result.get());
		for (const auto& figure : GetOpenFigures(path))
		{
			AddCap(outline, figure.start, CGPointMake(-figure.startTangent.x, -figure.startTangent.y), width, startCap);
			AddCap(outline, figure.end, figure.endTangent, width, endCap);
		}

		result.reset(outline);
	}

	if (result && transform) result.reset(CGPathCreateCopyByTransformingPath(result.get(), transform));
	return result;
}

Gfx::Rect Shape::GetBounds(bool useMatrix) const
{
	if (!m_Geometry) return {};

	const auto matrix = useMatrix ? GetShapeMatrix() : CGAffineTransformIdentity;
	PathPtr path(CGPathCreateCopyByTransformingPath(m_Geometry.get(), &matrix), CGPathRelease);
	CGRect bounds = CGPathGetPathBoundingBox(path.get());
	auto stroke = CreateStrokePath(&matrix);
	if (stroke) bounds = CGRectUnion(bounds, CGPathGetPathBoundingBox(stroke.get()));
	if (CGRectIsNull(bounds) || CGRectIsInfinite(bounds)) return {};

	return { (float)CGRectGetMinX(bounds), (float)CGRectGetMinY(bounds), (float)CGRectGetMaxX(bounds), (float)CGRectGetMaxY(bounds) };
}

CGAffineTransform Shape::GetShapeMatrix() const
{
	if (!m_TransformModifiers || !m_Geometry) return CGAffineTransformIdentity;

	const auto bounds = GetBounds(false);
	const auto& modifiers = *m_TransformModifiers;
	CGAffineTransform matrix = CGAffineTransformIdentity;
	for (auto type : modifiers.order)
	{
		CGAffineTransform next = CGAffineTransformIdentity;
		Gfx::Point point{};
		switch (type)
		{
		case TransformType::Rotate:
			point = GetTransformAnchor(bounds, modifiers.rotationAnchor, modifiers.rotationAnchorDefined);
			next = CGAffineTransformMakeRotation(modifiers.rotation * std::numbers::pi / 180);
			break;

		case TransformType::Scale:
			point = GetTransformAnchor(bounds, modifiers.scaleAnchor, modifiers.scaleAnchorDefined);
			next = CGAffineTransformMakeScale(modifiers.scale.width, modifiers.scale.height);
			break;

		case TransformType::Skew:
			point = GetTransformAnchor(bounds, modifiers.skewAnchor, modifiers.skewAnchorDefined);
			next = CGAffineTransformMake(1, std::tan(modifiers.skew.y * std::numbers::pi / 180), std::tan(modifiers.skew.x * std::numbers::pi / 180), 1, 0, 0);
			break;

		case TransformType::Offset:
			next = CGAffineTransformMakeTranslation(modifiers.offset.width, modifiers.offset.height);
			break;

		default:
			break;
		}

		// Adjust the translation to keep the transform anchor stationary.
		next.tx += point.x - point.x * next.a - point.y * next.c;
		next.ty += point.y - point.x * next.b - point.y * next.d;
		matrix = CGAffineTransformConcat(matrix, next);
	}

	return matrix;
}

bool Shape::ContainsPoint(Gfx::Point point, const Gfx::Transform& transformationMatrix)
{
	if (!m_Geometry) return false;

	const auto& t = transformationMatrix;
	const auto world = CGAffineTransformMake(t.m_11, t.m_12, t.m_21, t.m_22, t.m_Dx, t.m_Dy);
	const auto matrix = CGAffineTransformConcat(world, GetShapeMatrix());
	const CGPoint p = CGPointMake(point.x, point.y);
	if (CGPathContainsPoint(m_Geometry.get(), &matrix, p, m_FillMode == FillMode::Alternate)) return true;

	auto stroke = CreateStrokePath(&matrix);
	return stroke && CGPathContainsPoint(stroke.get(), nullptr, p, false);
}

bool Shape::CombineWith(Shape* otherShape, CombineMode mode)
{
	if (!m_Geometry) return false;
	if (!otherShape)
	{
		const auto matrix = GetShapeMatrix();
		m_Geometry.reset(CGPathCreateCopyByTransformingPath(m_Geometry.get(), &matrix));
		if (m_StrokePath) m_StrokePath.reset(CGPathCreateCopyByTransformingPath(m_StrokePath.get(), &matrix));
		m_TransformModifiers.reset();
		return m_Geometry != nullptr;
	}

	if (!otherShape->m_Geometry) return false;
	if (__builtin_available(macOS 13.0, *))
	{
		const auto matrix = otherShape->GetShapeMatrix();
		PathPtr other(CGPathCreateCopyByTransformingPath(otherShape->m_Geometry.get(), &matrix), CGPathRelease);

		// Normalize each input using its own fill rule before combining the paths.
		PathPtr first(CGPathCreateCopyByNormalizing(m_Geometry.get(), m_FillMode == FillMode::Alternate), CGPathRelease);
		PathPtr second(CGPathCreateCopyByNormalizing(other.get(), otherShape->m_FillMode == FillMode::Alternate), CGPathRelease);
		CGPathRef result = nullptr;
		switch (mode)
		{
		case CombineMode::Union:
			result = CGPathCreateCopyByUnioningPath(first.get(), second.get(), false);
			break;

		case CombineMode::Intersect:
			result = CGPathCreateCopyByIntersectingPath(first.get(), second.get(), false);
			break;

		case CombineMode::Xor:
			result = CGPathCreateCopyBySymmetricDifferenceOfPath(first.get(), second.get(), false);
			break;

		case CombineMode::Exclude:
			result = CGPathCreateCopyBySubtractingPath(first.get(), second.get(), false);
			break;
		}

		if (!result) return false;

		m_Geometry.reset(result);
		m_StrokePath.reset();
		m_FillMode = FillMode::Winding;
		return true;
	}

	return false;
}

void Shape::Paint(CGContextRef context, CGPathRef path, const BrushData& brush, bool evenOdd, const Gfx::Rect& bounds, const CGAffineTransform* gradientTransform) const
{
	if (!path || brush.type == BrushType::None) return;

	CGContextSaveGState(context);
	CGContextBeginPath(context);
	CGContextAddPath(context, path);
	if (brush.type == BrushType::Solid)
	{
		const auto& color = brush.color;
		CGContextSetRGBFillColor(context, color.r, color.g, color.b, color.a);
		CGContextDrawPath(context, evenOdd ? kCGPathEOFill : kCGPathFill);
	}
	else if (brush.gradient && !brush.gradient->stops.IsEmpty())
	{
		const auto& gradient = *brush.gradient;
		if (evenOdd)
		{
			CGContextEOClip(context);
		}
		else
		{
			CGContextClip(context);
		}

		if (gradientTransform) CGContextConcatCTM(context, *gradientTransform);
		auto stops = gradient.stops.m_Stops;
		std::stable_sort(stops.begin(), stops.end(), [](const auto& a, const auto& b) { return a.position < b.position; });
		std::vector<CGColorRef> colors;
		std::vector<CGFloat> positions;
		for (const auto& stop : stops)
		{
			colors.push_back(CGColorCreateSRGB(stop.color.r, stop.color.g, stop.color.b, stop.color.a));
			positions.push_back(std::clamp((CGFloat)stop.position, 0.0, 1.0));
		}

		CFArrayRef array = CFArrayCreate(nullptr, (const void**)colors.data(), colors.size(), &kCFTypeArrayCallBacks);
		CGColorSpaceRef space = CGColorSpaceCreateWithName(gradient.altGamma ? kCGColorSpaceLinearSRGB : kCGColorSpaceSRGB);
		CGGradientRef cgGradient = CGGradientCreateWithColors(space, array, positions.data());
		CFRelease(array);
		CGColorSpaceRelease(space);
		for (auto color : colors) CGColorRelease(color);
		if (cgGradient)
		{
			const auto options = kCGGradientDrawsBeforeStartLocation | kCGGradientDrawsAfterEndLocation;
			if (brush.type == BrushType::LinearGradient)
			{
				const auto start = Util::FindEdgePoint(gradient.linearAngle, bounds.left, bounds.top, bounds.right, bounds.bottom);
				const auto end = Util::FindEdgePoint(gradient.linearAngle + 180, bounds.left, bounds.top, bounds.right, bounds.bottom);
				CGContextDrawLinearGradient(context, cgGradient, CGPointMake(start.x, start.y), CGPointMake(end.x, end.y), options);
			}
			else
			{
				Gfx::Point offset, center, radius;
				gradient.GetRadialParameters(bounds, offset, center, radius);
				if (radius.x > 0 && radius.y > 0)
				{
					// Scale the circular gradient to the requested elliptical radii.
					CGContextTranslateCTM(context, center.x, center.y);
					CGContextScaleCTM(context, radius.x, radius.y);
					CGContextDrawRadialGradient(context, cgGradient, CGPointMake(offset.x / radius.x, offset.y / radius.y), 0, CGPointZero, 1, options);
				}
			}

			CGGradientRelease(cgGradient);
		}
	}

	CGContextRestoreGState(context);
}

}  // namespace Gfx
