// Copyright (c) Rainmeter Team. Source code licensed under GNU GPL v2 (see LICENSE file).

#include "StdAfx.h"
#include "SkinPosition.h"
#include "SkinSelectionOverlay.h"
#include "../Common/UnitTest.h"

TEST_CLASS(Library_SkinPosition_Test)
{
public:
	TEST_METHOD(TestStationaryMoveLoopRelease)
	{
		SkinMoveLoop loop;
		const POINT press{ -260, 90 };
		Assert::IsFalse(loop.Entered());
		loop.Enter();
		Assert::IsTrue(loop.IsStationaryRelease(press, press, true, false));
		Assert::IsFalse(loop.IsStationaryRelease(press, press, false, false));
		Assert::IsFalse(loop.IsStationaryRelease(press, press, true, true));
		Assert::IsFalse(loop.IsStationaryRelease(press, { -260, 91 }, true, false));
		Assert::IsFalse(loop.IsStationaryRelease(press, { -259, 90 }, true, false));
	}

	TEST_METHOD(TestMoveLoopMoving)
	{
		const POINT start{ -300, 40 };
		const POINT press{ -260, 90 };
		SkinMoveLoop loop;
		loop.Enter();
		loop.OnMoving(start, start, press, press);
		loop.OnMoving(start, start, press, press);
		Assert::IsTrue(loop.IsStationaryRelease(press, press, true, false));

		// A constrained drag can leave the window in place.
		loop.OnMoving(start, start, press, { -260, 91 });
		loop.OnMoving(start, start, press, press);
		Assert::IsFalse(loop.IsStationaryRelease(press, press, true, false));

		loop = {};
		loop.Enter();
		loop.OnMoving(start, { -299, 40 }, press, press);
		loop.OnMoving(start, start, press, press);
		Assert::IsFalse(loop.IsStationaryRelease(press, press, true, false));
	}

	TEST_METHOD(TestMoveLoopSuppression)
	{
		const POINT press{ 25, 40 };
		SkinMoveLoop loop;
		loop.Enter();
		loop.SuppressClick();  // Moved away and back, constrained drag, or canceled.
		Assert::IsFalse(loop.IsStationaryRelease(press, press, true, false));
		loop = {};
		loop.SuppressClick();  // Capture transferred before loop entry.
		loop.Enter();
		Assert::IsFalse(loop.IsStationaryRelease(press, press, true, false));
		loop = {};
		loop.Enter();
		Assert::IsTrue(loop.IsStationaryRelease(press, press, true, false));
	}

	TEST_METHOD(TestSelectedSkinDragArea)
	{
		for (int size = 1; size <= 40; ++size)
		{
			const RECT rect = { 0, 0, size, size };
			for (int i = size / 4; i < size - size / 4; ++i)
			{
				Assert::AreEqual(HTCLIENT, SkinSelectionOverlay::HitTestZoomDragRect(rect, { i, i }));
			}
		}
		const RECT strip = { 0, 0, 150, 16 };
		Assert::AreEqual(HTTOP, SkinSelectionOverlay::HitTestZoomDragRect(strip, { 75, 0 }));
		Assert::AreEqual(HTBOTTOMRIGHT, SkinSelectionOverlay::HitTestZoomDragRect(strip, { 149, 15 }));
		Assert::AreEqual(HTCLIENT, SkinSelectionOverlay::HitTestZoomDragRect(strip, { 75, 8 }));
	}

	TEST_METHOD(TestSelectionDragAcrossDpi)
	{
		const POINT offset = { 150, -151 };
		const POINT dest = SkinSelectionOverlay::GetDragPosition({ -500, 400 }, offset, 144, 96);
		Assert::AreEqual(-400L, dest.x);
		Assert::AreEqual(299L, dest.y);
		const POINT back = SkinSelectionOverlay::GetDragPosition({ 20, 200 }, offset, 144, 144);
		Assert::AreEqual(170L, back.x);
		Assert::AreEqual(49L, back.y);
	}

	TEST_METHOD(TestSelectionSharedEdges)
	{
		using Anchor = SkinSelectionOverlay::DragAnchor;
		const RECT dragged = { 0, 0, 100, 60 };
		Assert::IsTrue(SkinSelectionOverlay::GetDragAnchor(dragged, { -100, 5, 0, 65 }) == Anchor::Right);
		Assert::IsTrue(SkinSelectionOverlay::GetDragAnchor(dragged, { 100, -5, 200, 55 }) == Anchor::Left);
		Assert::IsTrue(SkinSelectionOverlay::GetDragAnchor(dragged, { 10, -60, 110, 0 }) == Anchor::Bottom);
		Assert::IsTrue(SkinSelectionOverlay::GetDragAnchor(dragged, { -10, 60, 90, 120 }) == Anchor::Top);

		// A gap, an overlap or a shared corner must not change the original offset.
		Assert::IsTrue(SkinSelectionOverlay::GetDragAnchor(dragged, { -101, 0, -1, 60 }) == Anchor::None);
		Assert::IsTrue(SkinSelectionOverlay::GetDragAnchor(dragged, { -99, 0, 1, 60 }) == Anchor::None);
		Assert::IsTrue(SkinSelectionOverlay::GetDragAnchor(dragged, { -100, -60, 0, 0 }) == Anchor::None);
	}

	TEST_METHOD(TestSelectionDragAcrossSharedEdge)
	{
		using Anchor = SkinSelectionOverlay::DragAnchor;
		const RECT dragged = { -50, -20, 250, 160 };
		const SIZE other = { 100, 60 };
		const POINT offset = { -300, 15 };
		const POINT pos = SkinSelectionOverlay::GetDragPosition({ dragged.left, dragged.top }, offset, 288, 288);
		const POINT left = SkinSelectionOverlay::GetAnchoredPosition(pos, Anchor::Right, dragged, other);
		Assert::AreEqual(dragged.left, left.x + other.cx);
		Assert::AreEqual(pos.y, left.y);

		const POINT above = SkinSelectionOverlay::GetAnchoredPosition(pos, Anchor::Bottom, dragged, other);
		Assert::AreEqual(dragged.top, above.y + other.cy);
		Assert::AreEqual(pos.x, above.x);

		const POINT unchanged = SkinSelectionOverlay::GetAnchoredPosition(pos, Anchor::None, dragged, other);
		Assert::AreEqual(pos.x, unchanged.x);
		Assert::AreEqual(pos.y, unchanged.y);
	}

	TEST_METHOD(TestSelectionDragFractionalDpi)
	{
		// At 125% a 101-unit skin is 126 pixels wide. Scaling that rounded offset to
		// 175% gives 176 pixels, but the actual width at 175% is 177 pixels.
		const RECT dragged = { 0, 0, 177, 177 };
		const POINT pos = SkinSelectionOverlay::GetDragPosition({ 0, 0 }, { 126, 126 }, 120, 168);
		const SIZE other = { 73, 59 };
		using Anchor = SkinSelectionOverlay::DragAnchor;
		const POINT right = SkinSelectionOverlay::GetAnchoredPosition(pos, Anchor::Left, dragged, other);
		Assert::AreEqual(dragged.right, right.x);
		Assert::AreEqual(pos.y, right.y);
		const POINT below = SkinSelectionOverlay::GetAnchoredPosition(pos, Anchor::Top, dragged, other);
		Assert::AreEqual(dragged.bottom, below.y);
		Assert::AreEqual(pos.x, below.x);
	}

	TEST_METHOD(TestSelectionNudgeAcrossDpi)
	{
		SkinSelectionOverlay::Nudge left = { nullptr, { -105, 0, 0, 105 } };
		SkinSelectionOverlay::Nudge right = { nullptr, { 0, 0, 105, 105 } };
		left.CheckSharedEdge(right);
		right.CheckSharedEdge(left);
		Assert::IsTrue(left.adjacent && right.adjacent);
		Assert::IsFalse(right.GetPosition(1, 0).has_value());

		const auto pos = left.GetPosition(1, 0);
		Assert::IsTrue(pos && pos->x == -104 && pos->y == 0);
		left.resized = { -104, 0, 211, 315 };
		left.moved = true;
		const auto next = right.GetPosition(1, 0);
		Assert::IsTrue(next && next->x == 211 && next->y == 0);
	}

	TEST_METHOD(TestSelectionNudgeGrid)
	{
		SkinSelectionOverlay::Nudge left = { nullptr, { 0, 177, 177, 354 } };
		SkinSelectionOverlay::Nudge above = { nullptr, { 177, 0, 354, 177 } };
		SkinSelectionOverlay::Nudge item = { nullptr, { 177, 177, 354, 354 } };
		item.CheckSharedEdge(left);
		item.CheckSharedEdge(above);
		above.resized = { 126, -10, 252, 116 };
		above.moved = true;
		Assert::IsFalse(item.GetPosition(0, -10).has_value());

		left.resized = { 0, 116, 126, 242 };
		left.moved = true;
		const auto pos = item.GetPosition(0, -10);
		Assert::IsTrue(pos && pos->x == 126 && pos->y == 116);
	}

	TEST_METHOD(TestSelectionNudgePartialGrid)
	{
		// The right column has already grown to 300%. Its lower skin no longer
		// touches the left column and must follow the skin above it.
		SkinSelectionOverlay::Nudge above = { nullptr, { 0, 0, 315, 315 } };
		SkinSelectionOverlay::Nudge item = { nullptr, { 0, 315, 315, 630 } };
		item.CheckSharedEdge(above);
		above.resized = { 211, 0, 526, 315 };
		above.moved = true;
		const auto pos = item.GetPosition(1, 0);
		Assert::IsTrue(pos && pos->x == 211 && pos->y == 315);

		// A partial shared edge does not imply alignment.
		SkinSelectionOverlay::Nudge offset = { nullptr, { 5, 315, 320, 630 } };
		offset.CheckSharedEdge(above);
		const auto next = offset.GetPosition(1, 0);
		Assert::IsTrue(next && next->x == 6 && next->y == 315);
	}

	TEST_METHOD(TestSelectionNudgePreservesOffsets)
	{
		const SkinSelectionOverlay::Nudge other = { nullptr, { 0, 0, 100, 60 } };
		for (int x : { 99, 101 })
		{
			SkinSelectionOverlay::Nudge item = { nullptr, { x, 0, x + 100, 60 } };
			item.CheckSharedEdge(other);
			Assert::IsFalse(item.adjacent);
			const auto pos = item.GetPosition(-10, 0);
			Assert::IsTrue(pos && pos->x == x - 10 && pos->y == 0);
		}
	}

	TEST_METHOD(TestOppositeEdgeOption)
	{
		SkinPositionOption option(L'R');
		option.windowOption = L"10R";

		const float value = option.ParseWindowOption({});
		const int resolvedPos = option.ResolveLogicalPosition(value, 100, 1000);

		Assert::IsTrue(option.fromOpposite);
		Assert::AreEqual(1090, resolvedPos);
	}

	TEST_METHOD(TestPercentageOption)
	{
		SkinPositionOption option(L'R');
		option.windowOption = L"25%";

		const float value = option.ParseWindowOption({});
		const int resolvedPos = option.ResolveLogicalPosition(value, 100, 800);

		Assert::IsTrue(option.percentage);
		Assert::AreEqual(300, resolvedPos);
	}

	TEST_METHOD(TestBottomEdgeOption)
	{
		SkinPositionOption option(L'B');
		option.windowOption = L"10B";

		const float value = option.ParseWindowOption({});
		const int resolvedPos = option.ResolveLogicalPosition(value, 50, 600);

		Assert::IsTrue(option.fromOpposite);
		Assert::AreEqual(640, resolvedPos);
	}

	TEST_METHOD(TestNegativeOption)
	{
		SkinPositionOption option(L'R');
		option.windowOption = L"-100";

		const float value = option.ParseWindowOption({});
		const int resolvedPos = option.ResolveLogicalPosition(value, 10, 1000);

		Assert::AreEqual(-90, resolvedPos);
	}

	TEST_METHOD(TestNegativeOptionFromRight)
	{
		SkinPositionOption option(L'R');
		option.windowOption = L"-100R";

		const float value = option.ParseWindowOption({});
		const int resolvedPos = option.ResolveLogicalPosition(value, 50, 1000);

		Assert::IsTrue(option.fromOpposite);
		Assert::AreEqual(1150, resolvedPos);
	}

	TEST_METHOD(TestAnchorOption)
	{
		SkinPositionOption option(L'R');
		option.windowOption = L"100";
		option.anchorOption = L"10";

		option.ParseAnchorOption(200, 1.0f);
		const float value = option.ParseWindowOption({});
		const int resolvedPos = option.ResolveLogicalPosition(value, 0, 1000);

		Assert::AreEqual(10, option.anchorPos);
		Assert::AreEqual(90, resolvedPos);
	}

	TEST_METHOD(TestOppositeAnchorOption)
	{
		SkinPositionOption option(L'R');
		option.windowOption = L"100";
		option.anchorOption = L"10R";

		option.ParseAnchorOption(200, 1.0f);
		const float value = option.ParseWindowOption({});
		const int resolvedPos = option.ResolveLogicalPosition(value, 0, 1000);

		Assert::IsTrue(option.anchorFromOpposite);
		Assert::AreEqual(190, option.anchorPos);
		Assert::AreEqual(-90, resolvedPos);
	}

	TEST_METHOD(TestPercentageAnchorOption)
	{
		SkinPositionOption option(L'R');
		option.windowOption = L"100";
		option.anchorOption = L"25%";

		option.ParseAnchorOption(200, 1.0f);
		const float value = option.ParseWindowOption({});
		const int resolvedPos = option.ResolveLogicalPosition(value, 0, 1000);

		Assert::IsTrue(option.anchorPercentage);
		Assert::AreEqual(50, option.anchorPos);
		Assert::AreEqual(50, resolvedPos);
	}

	TEST_METHOD(TestOppositePercentageAnchorOption)
	{
		SkinPositionOption option(L'R');
		option.windowOption = L"100";
		option.anchorOption = L"25%R";

		option.ParseAnchorOption(200, 1.0f);
		const float value = option.ParseWindowOption({});
		const int resolvedPos = option.ResolveLogicalPosition(value, 0, 1000);

		Assert::IsTrue(option.anchorPercentage);
		Assert::IsTrue(option.anchorFromOpposite);
		Assert::AreEqual(150, option.anchorPos);
		Assert::AreEqual(-50, resolvedPos);
	}
	TEST_METHOD(TestZoomChangesAnchorPosition)
	{
		SkinPositionOption option(L'R');
		option.windowOption = L"100";
		option.anchorOption = L"10";

		option.ParseAnchorOption(200, 1.0f);
		Assert::AreEqual(10, option.anchorPos);

		option.ParseAnchorOption(200, 2.0f);
		const float value = option.ParseWindowOption({});
		const int resolvedPos = option.ResolveLogicalPosition(value, 0, 1000);

		Assert::AreEqual(20, option.anchorPos);
		Assert::AreEqual(80, resolvedPos);
	}
};
