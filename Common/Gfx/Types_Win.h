// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#pragma once

#include <d2d1_1.h>

namespace Gfx {

using Point = D2D1_POINT_2F;
using Size = D2D1_SIZE_F;
using Rect = D2D1_RECT_F;
using GradientStop = D2D1_GRADIENT_STOP;

class Transform
{
public:
	Transform(float m11, float m12, float m21, float m22, float dx, float dy) : m_Matrix(m11, m12, m21, m22, dx, dy) {}

	static Transform Identity() { return Transform(D2D1::Matrix3x2F::Identity()); }
	static Transform Translation(float x, float y) { return Transform(D2D1::Matrix3x2F::Translation(x, y)); }
	static Transform Rotation(float degrees, Point center = {}) { return Transform(D2D1::Matrix3x2F::Rotation(degrees, center)); }

	bool IsIdentity() const { return m_Matrix.IsIdentity(); }
	Transform operator*(const Transform& rhs) const { return Transform(m_Matrix * rhs.m_Matrix); }

private:
	friend class Canvas;
	friend class Shape;

	explicit Transform(const D2D1::Matrix3x2F& matrix) : m_Matrix(matrix) {}

	D2D1::Matrix3x2F m_Matrix;
};

using ColorMatrixStorage = D2D1_MATRIX_5X4_F;

}  // namespace Gfx
