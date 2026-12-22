#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <StlUnboundedDeque.h>

#include "../StlDequeSupport.h"

namespace TestFixture38Checks {
	using namespace Stl;
	using enum WindowEnd;
	using enum WindowAction;

	constexpr bool is(WindowPlan v_Plan, WindowAction v_Action, size_t v_Capacity, size_t v_Head) noexcept {
		return v_Plan.m_Action == v_Action && v_Plan.m_Capacity == v_Capacity && v_Plan.m_Head == v_Head;
	}

	// First push.
	static_assert(is(WindowOps::plan(0, 0, 0, 0, 1, Back), Grow, 16, 0));
	static_assert(is(WindowOps::plan(0, 0, 0, 0, 1, Front), Grow, 16, 16));
	// The 320-slot walkthrough: 176 live slides by half the gap, both ways.
	static_assert(is(WindowOps::plan(72, 248, 320, 0, 1, Back), None, 320, 72));
	static_assert(is(WindowOps::plan(144, 320, 320, 0, 1, Back), Slide, 320, 72));
	static_assert(is(WindowOps::plan(0, 176, 320, 0, 1, Front), Slide, 320, 72));
	// Past two thirds it grows and keeps the far gap.
	static_assert(is(WindowOps::plan(90, 320, 320, 0, 1, Back), Grow, 517, 90));
	static_assert(is(WindowOps::plan(0, 230, 320, 0, 1, Front), Grow, 517, 197));
	// A full stack grows in place.
	static_assert(is(WindowOps::plan(0, 320, 320, 0, 1, Back), Grow, 517, 0));
	// Shrink: centred when both ends are in use, pinned when only one is, straight to size, never below the reservation.
	static_assert(is(WindowOps::plan(260, 320, 320, 0, 1, Back), Shrink, 197, 68));
	static_assert(is(WindowOps::plan(0, 60, 320, 0, 1, Back), Shrink, 197, 0));
	static_assert(is(WindowOps::plan(260, 320, 320, 0, 1, Front), Shrink, 197, 137));
	static_assert(is(WindowOps::plan(0, 10, 139105, 0, 1, Back), Shrink, 38, 0));
	static_assert(is(WindowOps::plan(0, 10, 139105, 1000, 1, Back), Shrink, 1500, 0));
	static_assert(is(WindowOps::plan(0, 10, 1500, 1000, 1, Back), None, 1500, 0));
	// No resizing allowed: slides whatever the cost, reports Grow when nothing fits.
	static_assert(is(WindowOps::plan(2, 320, 320, 0, 1, Back, false), Slide, 320, 1));
	static_assert(is(WindowOps::plan(0, 320, 320, 0, 1, Back, false), Grow, 320, 0));
	static_assert(WindowOps::reserveCapacity(0) == 16 && WindowOps::reserveCapacity(1000) == 1500 && WindowOps::reserveCapacity(13) == 21);
}

class TestFixture38 final
	: public Hades::Runtime::IFixture<TestFixture38, Hades::Runtime::NullDeviceAdapter> {
public:
	explicit TestFixture38(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace TestFixture38Checks;

		// Every small window, both ends: the plan always leaves room for the push and stays inside the buffer.
		for (size_t l_cap = 16; l_cap <= 60; ++l_cap) {
			for (size_t l_head = 0; l_head <= l_cap; ++l_head) {
				for (size_t l_tail = l_head; l_tail <= l_cap; ++l_tail) {
					const size_t l_live = l_tail - l_head;
					for (const size_t l_count : { 1, 2, 5, 17, 70 }) {
						for (const size_t l_reserved : { 0, 12, 30 }) {
							if (WindowOps::reserveCapacity(l_reserved) > l_cap) continue;
							for (const WindowEnd l_end : { Front, Back }) {
								for (const bool l_resize : { true, false }) {
									const WindowPlan l_plan = WindowOps::plan(l_head, l_tail, l_cap, l_reserved, l_count, l_end, l_resize);
									const bool l_fits = l_live + l_count <= l_cap;
									// The shortcut never disagrees with the full plan.
									if (l_count == 1 && l_resize && WindowOps::fitsInPlace(l_end == Back ? l_cap - l_tail : l_head, l_live, l_cap, l_reserved)) STL_TEST_CHECK(l_plan.m_Action == None);
									if (!l_resize) {
										STL_TEST_CHECK(l_plan.m_Capacity == l_cap && l_plan.m_Action != Shrink);
										STL_TEST_CHECK((l_plan.m_Action == Grow) == !l_fits);
										if (!l_fits) continue;
									}
									const size_t l_newTail = l_plan.m_Head + l_live;
									STL_TEST_CHECK(l_newTail <= l_plan.m_Capacity);
									STL_TEST_CHECK((l_end == Back ? l_plan.m_Capacity - l_newTail : l_plan.m_Head) >= l_count);
									if (l_plan.m_Action == None) STL_TEST_CHECK(l_plan.m_Head == l_head && l_plan.m_Capacity == l_cap);
									if (l_plan.m_Action == Slide) STL_TEST_CHECK(l_plan.m_Head != l_head && l_plan.m_Capacity == l_cap);
									if (l_plan.m_Action == Grow && l_resize) STL_TEST_CHECK(l_plan.m_Capacity > l_cap && l_live + l_count > l_reserved);
									if (l_plan.m_Action == Shrink) STL_TEST_CHECK(l_plan.m_Capacity < l_cap && l_plan.m_Capacity >= WindowOps::reserveCapacity(l_reserved));
								}
							}
						}
					}
				}
			}
		}
	}

	void resetImpl(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept {
		(void)ro_Adapter;
	}

	void teardownImpl() noexcept {}

	uint64_t getDeterminismHashImpl() noexcept {
		return 0;
	}
};
