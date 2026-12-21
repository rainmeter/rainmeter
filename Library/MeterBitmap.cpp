// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "MeterBitmap.h"
#include "Measure.h"
#include "Skin.h"
#include <algorithm>
#include <cmath>
#include "../Common/TimeUtil.h"
#include "../Common/Gfx/Canvas.h"
#include "../Common/Gfx/Util/Geometry.h"

MeterBitmap::MeterBitmap(Skin* skin, const WCHAR* name) : Meter(skin, name),
	m_Image(USTR("BitmapImage"), nullptr, true, skin),
	m_ZeroFrame(false),
	m_FrameCount(1),
	m_TransitionFrameCount(0),
	m_Align(ALIGN_LEFT),
	m_Extend(false),
	m_Separation(0),
	m_Digits(0),
	m_Value(0.0),
	m_TransitionStartTicks(0),
	m_TransitionStartValue(0.0)
{
}

MeterBitmap::~MeterBitmap()
{
}

void MeterBitmap::Initialize()
{
	Meter::Initialize();

	// Load the bitmaps if defined
	if (!m_ImageName.empty())
	{
		m_Image.LoadImage(m_ImageName);

		if (m_Image.IsLoaded())
		{
			Gfx::Bitmap* bitmap = m_Image.GetImage();

			m_W = bitmap->GetWidth();
			m_H = bitmap->GetHeight();

			int extraSpace = (m_Digits - 1) * m_Separation;
			extraSpace = std::max(0, extraSpace);

			int digits = std::max(1, m_Digits);

			if (m_H > m_W)
			{
				m_H = (m_H / m_FrameCount);

				if (m_Extend)  // Increase meter height to account for BitmapDigigts and BitmapSeparation options
				{
					m_H *= digits;
					m_H += extraSpace;
				}
			}
			else
			{
				m_W = (m_W / m_FrameCount);

				if (m_Extend)  // Increase meter width to account for BitmapDigigts and BitmapSeparation options
				{
					m_W *= digits;
					m_W += extraSpace;
				}
			}

			m_W += GetWidthPadding();
			m_H += GetHeightPadding();
		}
	}
	else if (m_Image.IsLoaded())
	{
		m_Image.DisposeImage();
	}
}

void MeterBitmap::InvalidateDeviceResources()
{
	Meter::InvalidateDeviceResources();
	m_Image.InvalidateDeviceResources();
}

bool MeterBitmap::HitTest(int x, int y)
{
	if (m_Extend)
	{
		if (!Meter::HitTestContainer(x, y))
		{
			return false;
		}

		// Calc the number of numbers
		int numOfNums = 0;

		if (m_Digits > 0)
		{
			numOfNums = m_Digits;
		}
		else
		{
			int tmpValue = (int)m_Value;
			tmpValue = std::max(0, tmpValue);		// Only positive integers are supported

			int realFrames = (m_FrameCount / (m_TransitionFrameCount + 1));
			do
			{
				++numOfNums;
				if (realFrames == 1)
				{
					tmpValue /= 2;
				}
				else
				{
					tmpValue /= realFrames;
				}
			}
			while (tmpValue > 0);
		}

		const FLOAT xF = (FLOAT)GetX();
		const FLOAT yF = (FLOAT)GetY();
		Gfx::Rect rect = Gfx::Rect(
			xF,
			yF,
			xF + (FLOAT)(m_W * numOfNums + (numOfNums - 1) * m_Separation),
			yF + (FLOAT)m_H);

		if (m_Align == ALIGN_CENTER)
		{
			FLOAT offset = -(rect.right - rect.left) / 2.0f;
			rect.left += offset;
			rect.right += offset;
		}
		else if (m_Align == ALIGN_RIGHT)
		{
			FLOAT offset = -(rect.right - rect.left) / 2.0f;
			rect.left += offset;
			rect.right += offset;
		}

		if (Gfx::Util::RectContains(rect, Gfx::Point((FLOAT)x, (FLOAT)y)))
		{
			return true;
		}

		return false;
	}
	else
	{
		return Meter::HitTest(x, y);
	}
}

void MeterBitmap::ReadOptions(ConfigParser::OptionReader& reader)
{
	auto& parser = m_Skin->GetParser();
	// Store the current values so we know if the image needs to be updated
	UString oldImageName = m_ImageName;

	Meter::ReadOptions(reader);

	reader.ReadString<"BitmapImage">(m_ImageName, USTR(""));
	if (!m_ImageName.empty())
	{
		// Read tinting options
		m_Image.ReadOptions(parser, reader);
	}

	m_FrameCount = std::max(1, reader.ReadInt<"BitmapFrames">(1));
	m_ZeroFrame = reader.ReadBool<"BitmapZeroFrame">(false);

	m_Separation = reader.ReadInt<"BitmapSeparation">(0);
	m_Extend = reader.ReadBool<"BitmapExtend">(false);
	m_Digits = reader.ReadInt<"BitmapDigits">(0);

	m_TransitionFrameCount = std::clamp(reader.ReadInt<"BitmapTransitionFrames">(0), 0, m_FrameCount - 1);

	static constexpr ConfigParser::EnumOption<METER_ALIGNMENT> s_Aligns[] =
	{
		{ USTR("LEFT"), ALIGN_LEFT },
		{ USTR("RIGHT"), ALIGN_RIGHT },
		{ USTR("CENTER"), ALIGN_CENTER },
	};
	m_Align = reader.ReadEnum<"BitmapAlign">(ALIGN_LEFT, s_Aligns);

	if (m_Initialized)
	{
		Initialize();  // Reload the image
	}
}

bool MeterBitmap::Update()
{
	if (Meter::Update() && !m_Measures.empty())
	{
		Measure* measure = m_Measures[0];
		double value = (m_Extend) ? measure->GetValue() : measure->GetRelativeValue();

		if (m_TransitionFrameCount > 0)
		{
			int realFrames = m_FrameCount / (m_TransitionFrameCount + 1);
			if ((int)(value * realFrames) != (int)(m_Value * realFrames))
			{
				m_TransitionStartValue = m_Value;
				m_TransitionStartTicks = TimeUtil::GetTick();
			}
			else
			{
				m_TransitionStartTicks = 0;
			}
		}

		m_Value = value;

		return true;
	}

	return false;
}

bool MeterBitmap::HasActiveTransition()
{
	return m_TransitionStartTicks > 0 &&
		TimeUtil::GetTick() - m_TransitionStartTicks <= (uint64_t)(m_TransitionFrameCount + 1) * m_Skin->GetTransitionUpdate();
}

bool MeterBitmap::Draw(Gfx::Canvas& canvas)
{
	if (!Meter::Draw(canvas)) return false;

	int newX = 0;
	int newY = 0;

	if (m_FrameCount == 0 || !m_Image.IsLoaded()) return false;	// Unable to continue

	Gfx::Bitmap* bitmap = m_Image.GetImage();

	Gfx::Rect meterRect = GetMeterRectPadding();
	FLOAT drawW = meterRect.right - meterRect.left;
	FLOAT drawH = meterRect.bottom - meterRect.top;

	if (m_Extend)
	{
		// The 'BitmapExtend' option expands the meters width and/or height by the amount
		// of digits and separation. We need to subtract that amount here so that the meter
		// will draw in the correct place.
		int extraSpace = (m_Digits - 1) * m_Separation;
		extraSpace = std::max(0, extraSpace);

		int digits = std::max(1, m_Digits);

		if (bitmap->GetHeight() > bitmap->GetWidth())
		{
			FLOAT height = drawH;
			height -= extraSpace;
			height /= digits;
			meterRect.bottom = meterRect.top + height;
		}
		else
		{
			FLOAT width = drawW;
			width -= extraSpace;
			width /= digits;
			meterRect.right = meterRect.left + width;
		}

		FLOAT width = meterRect.right - meterRect.left;
		FLOAT height = meterRect.bottom - meterRect.top;

		int64_t value = (int64_t)m_Value;
		value = std::max<int64_t>(0, value);		// Only positive integers are supported

		int64_t transitionValue = (int64_t)m_TransitionStartValue;
		transitionValue = std::max<int64_t>(0, transitionValue);		// Only positive integers are supported

		// Calc the number of numbers
		int numOfNums = 0;

		if (m_Digits > 0)
		{
			numOfNums = m_Digits;
		}
		else
		{
			int64_t tmpValue = value;

			do
			{
				++numOfNums;
				if (m_FrameCount == 1)
				{
					tmpValue /= 2;
				}
				else
				{
					tmpValue /= m_FrameCount;
				}
			}
			while (tmpValue > 0);
		}

		// Blit the images
		int offset;
		if (m_Align == ALIGN_RIGHT)
		{
			offset = 0;
		}
		else if (m_Align == ALIGN_CENTER)
		{
			offset = numOfNums * ((int)width + m_Separation) / 2;
		}
		else
		{
			offset = numOfNums * ((int)width + m_Separation);
		}

		do
		{
			offset = offset - ((int)width + m_Separation);

			int realFrames = (m_FrameCount / (m_TransitionFrameCount + 1));
			int frame = (value % realFrames) * (m_TransitionFrameCount + 1);

			// If transition is ongoing the pick the correct frame
			if (m_TransitionStartTicks > 0)
			{
				int diffTicks = (int)(TimeUtil::GetTick() - m_TransitionStartTicks);

				int range = ((value % realFrames) - (transitionValue % realFrames)) * (m_TransitionFrameCount + 1);
				if (range < 0)
				{
					range += m_FrameCount;
				}
				int frameAdjustment = range * diffTicks / ((m_TransitionFrameCount + 1) * m_Skin->GetTransitionUpdate());
				if (frameAdjustment > range)
				{
					m_TransitionStartTicks = 0;		// The transition is over. Draw with the real value.
				}
				else
				{
					frame = (transitionValue % realFrames) * (m_TransitionFrameCount + 1);
					frame += frameAdjustment;
					frame %= m_FrameCount;
				}
			}

			//LogDebugF(USTR("[%llu] Value: %f Frame: %i (Transition = %ls)"), TimeUtil::GetTick(), m_Value, frame, m_TransitionStartTicks > 0 ? USTR("true") : USTR("false"));

			if (bitmap->GetHeight() > bitmap->GetWidth())
			{
				newX = 0;
				newY = (int)height * frame;
			}
			else
			{
				newX = (int)width * frame;
				newY = 0;
			}

			canvas.DrawBitmap(
				bitmap,
				Gfx::Rect(
					meterRect.left + (FLOAT)offset,
					meterRect.top,
					meterRect.right + (FLOAT)offset,
					meterRect.bottom),
				Gfx::Rect((FLOAT)newX, (FLOAT)newY, (FLOAT)newX + width, (FLOAT)newY + height));

			if (m_FrameCount == 1)
			{
				value /= 2;
				transitionValue /= 2;
			}
			else
			{
				value /= realFrames;
				transitionValue /= realFrames;
			}
			--numOfNums;
		}
		while (numOfNums > 0);
	}
	else
	{
		int frame = 0;
		int realFrames = (m_FrameCount / (m_TransitionFrameCount + 1));

		if (m_ZeroFrame)
		{
			// Use the first frame only if the value is zero
			if (m_Value > 0.0)
			{
				frame = (int)(m_Value * (realFrames - 1)) * (m_TransitionFrameCount + 1);
			}
		}
		else
		{
			// Select the correct frame linearly
			frame = std::min((int)(m_Value * realFrames), realFrames - 1) * (m_TransitionFrameCount + 1);
		}

		// If transition is ongoing the pick the correct frame
		if (m_TransitionStartTicks > 0)
		{
			int diffTicks = (int)(TimeUtil::GetTick() - m_TransitionStartTicks);

			if (diffTicks > ((m_TransitionFrameCount + 1) * m_Skin->GetTransitionUpdate()))
			{
				m_TransitionStartTicks = 0;		// The transition is over. Draw with the real value.
			}
			else
			{
				double range = (m_Value - m_TransitionStartValue);
				double adjustment = range * diffTicks / ((m_TransitionFrameCount + 1) * m_Skin->GetTransitionUpdate());
				double frameAdjustment = adjustment * m_FrameCount;

				frame = (int)(m_TransitionStartValue * realFrames) * (m_TransitionFrameCount + 1);
				frame += (int)frameAdjustment;
				frame %= m_FrameCount;
				frame = std::max(0, frame);
			}
		}

		//LogDebugF(USTR("[%llu] Value: %f Frame: %i (Transition = %ls)"), TimeUtil::GetTick(), m_Value, frame, m_TransitionStartTicks > 0 ? USTR("true") : USTR("false"));

		if (bitmap->GetHeight() > bitmap->GetWidth())
		{
			newX = 0;
			newY = frame * (int)drawH;
		}
		else
		{
			newX = frame * (int)drawW;
			newY = 0;
		}

		canvas.DrawBitmap(
			bitmap,
			meterRect,
			Gfx::Rect((FLOAT)newX, (FLOAT)newY, (FLOAT)newX + drawW, (FLOAT)newY + drawH));
	}

	return true;
}
