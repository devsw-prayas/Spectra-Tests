#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <memory>

#include <StlUnboundedDeque.h>

#include "../StlDequeSupport.h"

namespace TestFixture40Checks {
	using namespace StlDequeTest;
	using Ref = Stl::Memory::Allocators::AllocatorRef<TestAlloc>;
	template<typename T>
	using Deque = Stl::UnboundedDeque<T, Ref>;

	struct StatelessAlloc final {
		void* allocate(size_t v_Bytes, size_t v_Alignment) noexcept { return _aligned_malloc(v_Bytes, v_Alignment); }
		void deallocate(void* p_Ptr, size_t) noexcept { _aligned_free(p_Ptr); }
	};

	// A type can hold a deque of itself, and functions deduce through the deque.
	struct Node final {
		int m_Id{ 0 };
		Stl::UnboundedDeque<Node, StatelessAlloc> m_Kids;
	};
	template<typename T, typename A>
	T deduced(const Stl::UnboundedDeque<T, A>&) noexcept;
	static_assert(std::is_same_v<decltype(deduced(std::declval<const Deque<int>&>())), int>);

	static_assert(!std::is_copy_constructible_v<Deque<int>> && !std::is_copy_assignable_v<Deque<int>>);
	static_assert(std::is_nothrow_move_constructible_v<Deque<int>> && std::is_nothrow_move_assignable_v<Deque<int>>);
	static_assert(sizeof(Stl::UnboundedDeque<int, StatelessAlloc>) == 48);
	static_assert(Stl::Iterable::ContiguousLayout<Deque<int>>);

	template<typename T>
	void selfPush() noexcept {
		TestAlloc l_alloc;
		Deque<T> l_deque{ Ref(l_alloc) };
		// Pushes its own elements through every grow, slide and shrink.
		for (uint64_t l_i = 0; l_i < 8; ++l_i) STL_UNUSED(l_deque.emplaceBack(l_i + 100));
		for (int l_i = 0; l_i < 3000; ++l_i) {
			const uint64_t l_first = valueOf(l_deque.peekFront()), l_last = valueOf(l_deque.peekBack());
			STL_TEST_CHECK(l_deque.pushBack(l_deque[0]) && valueOf(l_deque.peekBack()) == l_first);
			STL_TEST_CHECK(l_deque.pushFront(l_deque[l_deque.size() - 2]) && valueOf(l_deque.peekFront()) == l_last);
			const size_t l_keep = (l_i / 300) % 2 ? 9 : 400;
			while (l_deque.size() > l_keep) (void)l_deque.popFront();
			const size_t l_n = l_deque.size();
			const uint64_t l_second = valueOf(l_deque[1]);
			STL_TEST_CHECK(l_deque.pushBackN(l_deque.data() + 1, 3) && l_deque.size() == l_n + 3 && valueOf(l_deque[l_n]) == l_second);
		}
	}
}

class TestFixture40 final
	: public Hades::Runtime::IFixture<TestFixture40, Hades::Runtime::NullDeviceAdapter> {
public:
	explicit TestFixture40(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace TestFixture40Checks;
		using namespace Stl::Iterable;

		selfPush<uint64_t>();
		selfPush<Pod>();
		selfPush<Obj>();
		STL_TEST_CHECK(Obj::s_live == 0);

		TestAlloc l_alloc;
		{
			// Nothing is allocated until the first push.
			Deque<uint64_t> l_deque{ Ref(l_alloc) };
			STL_TEST_CHECK(l_alloc.m_Calls == 0 && l_deque.capacity() == 0 && l_deque.at(0) == nullptr);

			// A stack that spikes and stays small gets its memory back on a push, never on a pop.
			for (uint64_t l_i = 0; l_i < 100000; ++l_i) STL_UNUSED(l_deque.pushBack(l_i));
			const size_t l_peak = l_deque.capacity();
			const uint64_t* l_first = l_deque.data();
			while (l_deque.size() > 10) (void)l_deque.popBack();
			STL_TEST_CHECK(l_deque.capacity() == l_peak && l_deque.data() == l_first);
			STL_UNUSED(l_deque.pushBack(1));
			STL_TEST_CHECK(l_deque.capacity() <= 64 && l_deque.size() == 11 && l_deque[9] == 9);

			// A failed shrink is silent.
			for (uint64_t l_i = 0; l_i < 1000; ++l_i) STL_UNUSED(l_deque.pushBack(l_i));
			while (l_deque.size() > 5) (void)l_deque.popBack();
			l_alloc.failNow();
			STL_TEST_CHECK(l_deque.pushBack(7) && l_deque.size() == 6 && l_deque.capacity() > 1000);
			l_alloc.allow();
		}

		{
			// reserve: no allocation until the count is passed, whichever ends are used.
			for (int l_mode = 0; l_mode < 4; ++l_mode) {
				Deque<uint64_t> l_deque{ Ref(l_alloc) };
				STL_TEST_CHECK(l_deque.reserve(1000));
				const size_t l_calls = l_alloc.m_Calls;
				Rng l_rng(l_mode + 1);
				for (int l_i = 0; l_i < 20000; ++l_i) {
					if (l_deque.size() == 1000 || (l_i % 5000 > 3000 && !l_deque.isEmpty())) (void)(l_mode & 1 ? l_deque.popBack() : l_deque.popFront());
					else STL_TEST_CHECK(l_mode == 1 || (l_mode == 3 && l_rng.below(2)) ? l_deque.pushFront(l_i) : l_deque.pushBack(l_i));
				}
				STL_TEST_CHECK(l_alloc.m_Calls == l_calls);
				STL_TEST_CHECK(l_deque.reserve(0));
				l_deque.clear();
				STL_UNUSED(l_deque.pushBack(1));
				STL_TEST_CHECK(l_deque.capacity() == 16);
			}
		}

		{
			// A move-only argument survives a failed push.
			Deque<std::unique_ptr<int>> l_deque{ Ref(l_alloc) };
			for (int l_i = 0; l_i < 16; ++l_i) STL_UNUSED(l_deque.emplaceBack(std::make_unique<int>(l_i)));
			auto l_extra = std::make_unique<int>(99);
			l_alloc.failNow();
			STL_TEST_CHECK(!l_deque.pushBack(std::move(l_extra)) && l_extra && *l_extra == 99 && l_deque.size() == 16);
			// With a slot free at the other end it slides rather than fail.
			STL_TEST_CHECK(*l_deque.popFront() == 0);
			STL_TEST_CHECK(l_deque.pushBack(std::move(l_extra)) && !l_extra && *l_deque.peekBack() == 99 && *l_deque.peekFront() == 1);
			l_alloc.allow();
		}

		{
			// Moves per push stay near 4 at worst, for a queue of any size.
			for (size_t l_live = 1; l_live <= 400; l_live += 7) {
				Deque<Obj> l_deque{ Ref(l_alloc) };
				for (size_t l_i = 0; l_i < l_live; ++l_i) STL_UNUSED(l_deque.emplaceBack(l_i));
				for (int l_i = 0; l_i < 1000; ++l_i) { STL_UNUSED(l_deque.emplaceBack(1)); Obj l_out; l_deque.popFrontN(&l_out, 1); }
				const long long l_before = Obj::s_moves;
				const int l_pushes = 4000;
				for (int l_i = 0; l_i < l_pushes; ++l_i) { STL_UNUSED(l_deque.emplaceBack(1)); Obj l_out; l_deque.popFrontN(&l_out, 1); }
				// Up to 2 more per slide for the new element, plus one slide of slack at the window edges.
				STL_TEST_CHECK(Obj::s_moves - l_before <= 6ll * l_pushes + 400);
			}
			STL_TEST_CHECK(Obj::s_live == 0);
		}

		{
			// clone, move and iteration.
			Deque<Obj> l_a{ Ref(l_alloc) }, l_b{ Ref(l_alloc) };
			for (uint64_t l_i = 0; l_i < 50; ++l_i) STL_TEST_CHECK(l_i & 1 ? l_a.emplaceBack(l_i) : l_a.emplaceFront(l_i));
			STL_UNUSED(l_b.emplaceBack(7));
			l_alloc.failNow();
			STL_TEST_CHECK(!l_a.clone(l_b) && l_b.size() == 1 && l_b[0].m_Value == 7);
			l_alloc.allow();
			STL_TEST_CHECK(l_a.clone(l_b) && l_b.size() == 50 && l_a.size() == 50);
			for (size_t l_i = 0; l_i < 50; ++l_i) STL_TEST_CHECK(l_a[l_i].m_Value == l_b[l_i].m_Value);

			size_t l_seen = 0;
			for (const Obj& ro_X : Iterate::on<ContiguousIter>(l_b)) STL_TEST_CHECK(ro_X.m_Value == l_a[l_seen++].m_Value);
			for (const Obj& ro_X : Iterate::on<ReverseContiguousIter>(std::as_const(l_b))) STL_TEST_CHECK(ro_X.m_Value == l_a[--l_seen].m_Value);
			STL_TEST_CHECK(l_seen == 0);

			Deque<Obj> l_c(std::move(l_a));
			STL_TEST_CHECK(l_a.isEmpty() && l_a.capacity() == 0 && l_c.size() == 50);
			l_b = std::move(l_c);
			STL_TEST_CHECK(l_c.isEmpty() && l_b.size() == 50 && l_b[25].m_Value == 1);
			STL_TEST_CHECK(l_a.emplaceBack(5) && l_a.size() == 1);
		}
		STL_TEST_CHECK(Obj::s_live == 0 && l_alloc.m_Live == 0 && l_alloc.m_LiveBytes == 0);

		Node l_root;
		for (int l_i = 0; l_i < 40; ++l_i) {
			STL_TEST_CHECK(l_root.m_Kids.emplaceBack());
			l_root.m_Kids.peekBack().m_Id = l_i;
			STL_TEST_CHECK(l_root.m_Kids.peekBack().m_Kids.emplaceBack());
		}
		STL_TEST_CHECK(l_root.m_Kids[17].m_Id == 17 && l_root.m_Kids[17].m_Kids.size() == 1);
	}

	void resetImpl(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept {
		(void)ro_Adapter;
	}

	void teardownImpl() noexcept {}

	uint64_t getDeterminismHashImpl() noexcept {
		return 0;
	}
};
