// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include "GradientStopCollection.h"
#include "Util/Geometry.h"
#include <array>
#include <memory>
#include <optional>
#include <vector>

#ifdef _WIN32
#include "Shape_Win.h"
#else
#include "Shape_Mac.h"
#endif  // _WIN32

namespace Gfx {

class Canvas;

enum class TransformType : BYTE
{
	Invalid = 0,
	Rotate,
	Scale,
	Skew,
	Offset,

	MAX  // number of transforms
};

enum class BrushType : BYTE
{
	None = 0,
	Solid,
	LinearGradient,
	RadialGradient,
	//Image
};

class Shape : private PlatformShape
{
public:
	Shape(const Shape& other);
	Shape(Shape&& other) = default;
	Shape& operator=(Shape&& other) = default;
	~Shape();

	static Shape None();
	static std::optional<Shape> Rectangle(FLOAT x, FLOAT y, FLOAT width, FLOAT height);
	static std::optional<Shape> RoundedRectangle(FLOAT x, FLOAT y, FLOAT width, FLOAT height, FLOAT xRadius, FLOAT yRadius);
	static std::optional<Shape> Ellipse(FLOAT x, FLOAT y, FLOAT xRadius, FLOAT yRadius);
	static std::optional<Shape> Line(FLOAT x1, FLOAT y1, FLOAT x2, FLOAT y2);
	static std::optional<Shape> Arc(FLOAT x1, FLOAT y1, FLOAT x2, FLOAT y2, FLOAT xRadius, FLOAT yRadius, FLOAT angle, Gfx::SweepDirection sweep, Gfx::ArcSize size, Gfx::FigureEnd ending);
	static std::optional<Shape> Curve(FLOAT x1, FLOAT y1, FLOAT x2, FLOAT y2, FLOAT cx1, FLOAT cy1, FLOAT cx2, FLOAT cy2, Gfx::FigureEnd ending);
	static std::optional<Shape> QuadraticCurve(FLOAT x1, FLOAT y1, FLOAT x2, FLOAT y2, FLOAT cx, FLOAT cy, Gfx::FigureEnd ending);
	static std::optional<Shape> Path(FLOAT x, FLOAT y, Gfx::FillMode fillMode);

	void InvalidateDeviceResources();

	Gfx::Rect GetBounds(bool useMatrix = true) const;
	bool IsShapeDefined();
	bool ContainsPoint(Gfx::Point point, const Gfx::Transform& transformationMatrix = Gfx::Transform::Identity());

	bool IsCombined() const { return m_IsCombined; }
	void SetCombined(bool combined = true) { m_IsCombined = combined; }
	bool CombineWith(Shape* otherShape, Gfx::CombineMode mode);

	void SetOffset(FLOAT x, FLOAT y) { GetTransformModifiers().offset = Gfx::Size(x, y); }
	void SetStrokeWidth(FLOAT strokeWidth);

	void SetRotation(FLOAT rotation, FLOAT anchorX, FLOAT anchorY, bool anchorDefined);
	void SetScale(FLOAT scaleX, FLOAT scaleY, FLOAT anchorX, FLOAT anchorY, bool anchorDefined);
	void SetSkew(FLOAT skewX, FLOAT skewY, FLOAT anchorX, FLOAT anchorY, bool anchorDefined);

	Gfx::StrokeProperties& GetStrokeProperties() { return GetStrokeData().properties; }
	void SetStrokeDashes(std::vector<FLOAT> dashes) { GetStrokeData().customDashes = std::move(dashes); }
	void CreateStrokeStyle(Gfx::StrokeTransform transformType = Gfx::StrokeTransform::Fixed);

	void SetFill(const Gfx::Color& color);
	void SetFill(FLOAT angle, Gfx::GradientStopCollection stops, bool altGamma);
	void SetFill(Gfx::Point offset, Gfx::Point center, Gfx::Point radius, Gfx::GradientStopCollection stops, bool altGamma);

	void SetStrokeFill(const Gfx::Color& color);
	void SetStrokeFill(FLOAT angle, Gfx::GradientStopCollection stops, bool altGamma);
	void SetStrokeFill(Gfx::Point offset, Gfx::Point center, Gfx::Point radius, Gfx::GradientStopCollection stops, bool altGamma);

	void ResetTransformOrder();
	bool AddToTransformOrder(TransformType type);
	void ValidateTransforms();

	// Only valid for path shapes:
	void AddPathLine(FLOAT x, FLOAT y);
	void AddPathArc(FLOAT x, FLOAT y, FLOAT xRadius, FLOAT yRadius, FLOAT angle, Gfx::SweepDirection direction, Gfx::ArcSize arcSize);
	void AddPathQuadraticCurve(FLOAT x, FLOAT y, FLOAT cx, FLOAT cy);
	void AddPathCubicCurve(FLOAT x, FLOAT y, FLOAT cx1, FLOAT cy1, FLOAT cx2, FLOAT cy2);
	void SetPathSegmentFlags(Gfx::PathSegment flags);
	void ClosePath(Gfx::FigureEnd ending);

private:
	friend class Canvas;

	Shape() = default;
	Shape& operator=(const Shape& other) = delete;

	enum class StrokeType : BYTE
	{
		Default = 0,
		Custom,
		Disabled
	};

	struct GradientData
	{
		void GetRadialParameters(const Gfx::Rect& bounds, Gfx::Point& offset, Gfx::Point& center, Gfx::Point& radius) const;

		FLOAT linearAngle = 0.0f;
		Gfx::Point radialOffset = Gfx::Point(0.0f, 0.0f);
		Gfx::Point radialCenter = Gfx::Point(0.0f, 0.0f);
		Gfx::Point radialRadius = Gfx::Point(0.0f, 0.0f);
		Gfx::GradientStopCollection stops;
		bool altGamma = false;
	};

	struct BrushData : PlatformShapeBrush
	{
		BrushData(const Gfx::Color& defaultColor) : color(defaultColor) {}
		void CopyFrom(const BrushData& other);
		GradientData& GetGradientData();
		void Invalidate();
		void Set(const Gfx::Color& color);
		void Set(FLOAT angle, Gfx::GradientStopCollection stops, bool altGamma);
		void Set(Gfx::Point offset, Gfx::Point center, Gfx::Point radius, Gfx::GradientStopCollection stops, bool altGamma);

		BrushType type = BrushType::Solid;
		Gfx::Color color = Gfx::Color(Gfx::Color::White);
		std::unique_ptr<GradientData> gradient{};
	};

	struct StrokeData : PlatformShapeStroke
	{
		void CopyFrom(const StrokeData& other);

		BrushData fill{ Gfx::Color(Gfx::Color::Black) };

		std::vector<FLOAT> customDashes;
		Gfx::StrokeProperties properties;
		FLOAT width = 1.0f;
	};

	struct TransformModifiers
	{
		std::array<TransformType, (size_t)TransformType::MAX - 1> order{};
		Gfx::Size offset = Gfx::Size(0.0f, 0.0f);

		FLOAT rotation = 0.0f;
		Gfx::Point rotationAnchor = Gfx::Point(0.0f, 0.0f);
		bool rotationAnchorDefined = false;

		Gfx::Point skew = Gfx::Point(0.0f, 0.0f);
		Gfx::Point skewAnchor = Gfx::Point(0.0f, 0.0f);
		bool skewAnchorDefined = false;

		Gfx::Size scale = Gfx::Size(1.0f, 1.0f);
		Gfx::Point scaleAnchor = Gfx::Point(0.0f, 0.0f);
		bool scaleAnchorDefined = false;
	};

	static Gfx::Point GetTransformAnchor(const Gfx::Rect& bounds, Gfx::Point anchor, bool defined);
	TransformModifiers& GetTransformModifiers();
	StrokeData& GetStrokeData();
	FLOAT GetStrokeWidth() const;

	bool m_IsCombined = false;
	StrokeType m_StrokeType = StrokeType::Default;

	std::unique_ptr<TransformModifiers> m_TransformModifiers{};
	std::unique_ptr<StrokeData> m_StrokeData{};
	BrushData m_Fill{ Gfx::Color(Gfx::Color::White) };

#ifdef _WIN32
	D2D1_MATRIX_3X2_F GetShapeMatrix() const;
	Microsoft::WRL::ComPtr<ID2D1Brush> GetFillBrush(ID2D1DeviceContext* target);
	Microsoft::WRL::ComPtr<ID2D1Brush> GetStrokeFillBrush(ID2D1DeviceContext* target);
	Microsoft::WRL::ComPtr<ID2D1Brush> GetBrush(ID2D1DeviceContext* target, BrushData& data);

	void CreateSolidBrush(ID2D1DeviceContext* target, Microsoft::WRL::ComPtr<ID2D1Brush>& brush, const Gfx::Color& color);
	void CreateLinearGradient(ID2D1DeviceContext* target, ID2D1GradientStopCollection* collection, Microsoft::WRL::ComPtr<ID2D1Brush>& brush, const FLOAT angle);
	void CreateRadialGradient(ID2D1DeviceContext* target, ID2D1GradientStopCollection* collection, BrushData& data);
	PathData& GetPathData();
	ID2D1StrokeStyle1* GetStrokeStyle() const;
#else
	CGAffineTransform GetShapeMatrix() const;
	PathPtr CreateStrokePath(const CGAffineTransform* transform) const;
	void Paint(CGContextRef context, CGPathRef path, const BrushData& brush, bool evenOdd, const Gfx::Rect& bounds, const CGAffineTransform* gradientTransform = nullptr) const;
#endif  // _WIN32
};

} // Gfx
