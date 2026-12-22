#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <deque>
#include <memory>

#include <StlRingDeque.h>

#include "../StlDequeSupport.h"

namespace TestFixture41Checks {
	using namespace StlDequeTest;
	using namespace Stl::Iterable;
	using Ref = Stl::Memory::Allocators::AllocatorRef<TestAlloc>;
	template<typename T>
	using Ring = Stl::RingDeque<T, Ref>;

	// Never fails, and does not say failure is expected: a full ring must not trap in Debug.
	struct PlainAlloc final {
		void* allocate(size_t v_Bytes, size_t v_Alignment) noexcept { return _aligned_malloc(v_Bytes, v_Alignment); }
		void deallocate(void* p_Ptr, size_t) noexcept { _aligned_free(p_Ptr); }
	};

	// A ring is never walked as flat memory.
	static_assert(RingLayout<Ring<int>> && !ContiguousLayout<Ring<int>>);
	static_assert(!std::is_copy_constructible_v<Ring<int>> && std::is_nothrow_move_constructible_v<Ring<int>> && std::is_nothrow_move_assignable_v<Ring<int>>);

	template<typename T>
	void same(Ring<T>& r_Ring, const std::deque<uint64_t>& ro_Model) noexcept {
		STL_TEST_CHECK(r_Ring.size() == ro_Model.size() && r_Ring.at(ro_Model.size()) == nullptr);
		for (size_t l_i = 0; l_i < ro_Model.size(); ++l_i) STL_TEST_CHECK(valueOf(r_Ring[l_i]) == ro_Model[l_i] && r_Ring.at(l_i) == &r_Ring[l_i]);
		size_t l_seen = 0;
		for (const T& ro_X : Iterate::on<RingIter>(r_Ring)) STL_TEST_CHECK(valueOf(ro_X) == ro_Model[l_seen++]);
		STL_TEST_CHECK(l_seen == ro_Model.size());
		for (const T& ro_X : Iterate::on<ReverseRingIter>(std::as_const(r_Ring))) STL_TEST_CHECK(valueOf(ro_X) == ro_Model[--l_seen]);
		STL_TEST_CHECK(l_seen == 0);
	}

	// Random operations against std::deque. The ring starts at counter 0, so front pushes run the counters below 0 at once.
	template<typename T>
	void fuzz(uint64_t v_Seed, size_t v_Capacity) noexcept {
		TestAlloc l_alloc;
		{
			Rng l_rng(v_Seed);
			Ring<T> l_ring(v_Capacity, Ref(l_alloc));
			std::deque<uint64_t> l_model;
			const size_t l_cap = l_ring.capacity();
			STL_TEST_CHECK(l_cap >= v_Capacity && (l_cap & (l_cap - 1)) == 0 && l_alloc.m_Calls == 0);
			size_t l_bias = 3;
			for (int l_i = 0; l_i < 3000; ++l_i) {
				if (l_i % 200 == 0) l_bias = 1 + l_rng.below(6);
				const bool l_back = l_rng.below(2) == 0;
				const size_t l_op = l_rng.below(20);
				if (l_op == 0) {
					const size_t l_n = l_rng.below(l_cap + 2);
					GuardedBuffer l_raw;
					l_raw.allocate((l_n + 1) * sizeof(T));
					T* l_src = reinterpret_cast<T*>(l_raw.data());
					for (size_t l_k = 0; l_k < l_n; ++l_k) ::new (static_cast<void*>(l_src + l_k)) T(l_i * 1000ull + l_k);
					const bool l_fits = l_model.size() + l_n <= l_cap;
					STL_TEST_CHECK(l_ring.pushBackN(l_src, l_n) == l_fits);
					for (size_t l_k = 0; l_k < l_n; ++l_k) {
						if (l_fits) l_model.push_back(l_i * 1000ull + l_k);
						l_src[l_k].~T();
					}
				} else if (l_op == 1) {
					T l_out[70];
					const size_t l_n = l_rng.below(70);
					const size_t l_got = l_ring.popFrontN(l_out, l_n);
					STL_TEST_CHECK(l_got == (l_n < l_model.size() ? l_n : l_model.size()));
					for (size_t l_k = 0; l_k < l_got; ++l_k) {
						STL_TEST_CHECK(valueOf(l_out[l_k]) == l_model.front());
						l_model.pop_front();
					}
				} else if (l_op == 2 && l_rng.below(20) == 0) {
					l_ring.clear();
					l_model.clear();
				} else if (l_rng.below(7) < l_bias) {
					const uint64_t l_value = l_rng.next();
					const bool l_room = l_model.size() < l_cap;
					STL_TEST_CHECK(l_ring.isFull() == !l_room);
					STL_TEST_CHECK((l_back ? l_ring.pushBack(T(l_value)) : l_ring.emplaceFront(l_value)) == l_room);
					if (l_room) l_back ? l_model.push_back(l_value) : l_model.push_front(l_value);
				} else {
					T l_out{};
					STL_TEST_CHECK((l_back ? l_ring.tryPopBack(l_out) : l_ring.tryPopFront(l_out)) == !l_model.empty());
					if (!l_model.empty()) {
						STL_TEST_CHECK(valueOf(l_out) == (l_back ? l_model.back() : l_model.front()));
						l_back ? l_model.pop_back() : l_model.pop_front();
					}
				}
				if (!l_model.empty()) STL_TEST_CHECK(valueOf(l_ring.peekBack()) == l_model.back() && valueOf(l_ring.peekFront()) == l_model.front());
				STL_TEST_CHECK(l_alloc.m_Calls <= 1);
				if (l_i % 16 == 0) same(l_ring, l_model);
			}

			Ring<T> l_copy(3, Ref(l_alloc));
			STL_TEST_CHECK(l_copy.pushBack(T(5)));
			l_alloc.failNow();
			if (!l_model.empty() && l_cap != 4) STL_TEST_CHECK(!l_ring.clone(l_copy) && l_copy.size() == 1 && l_copy.capacity() == 4 && valueOf(l_copy[0]) == 5);
			l_alloc.allow();
			STL_TEST_CHECK(l_ring.clone(l_copy) && l_copy.capacity() == l_cap);
			same(l_copy, l_model);
			same(l_ring, l_model);
			Ring<T> l_moved(std::move(l_ring));
			same(l_moved, l_model);
			STL_TEST_CHECK(l_ring.isEmpty() && l_ring.capacity() == l_cap && l_ring.pushBack(T(1)) && l_ring.size() == 1);
			l_ring = std::move(l_moved);
			same(l_ring, l_model);
		}
		STL_TEST_CHECK(l_alloc.m_Live == 0 && l_alloc.m_LiveBytes == 0);
	}
}

class TestFixture41 final
	: public Hades::Runtime::IFixture<TestFixture41, Hades::Runtime::NullDeviceAdapter> {
public:
	explicit TestFixture41(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace TestFixture41Checks;

		for (uint64_t l_seed = 1; l_seed <= 8; ++l_seed) {
			for (const size_t l_cap : { 0, 1, 2, 7, 16, 60 }) {
				fuzz<uint64_t>(l_seed, l_cap);
				fuzz<Pod>(l_seed, l_cap);
				fuzz<Obj>(l_seed, l_cap);
			}
		}
		STL_TEST_CHECK(Obj::s_live == 0);

		{
			// A full ring says no without trapping, and keeps the caller's object.
			Stl::RingDeque<std::unique_ptr<int>, PlainAlloc> l_ring(4);
			for (int l_i = 0; l_i < 4; ++l_i) STL_TEST_CHECK(l_ring.pushBack(std::make_unique<int>(l_i)));
			auto l_extra = std::make_unique<int>(9);
			STL_TEST_CHECK(!l_ring.pushBack(std::move(l_extra)) && !l_ring.pushFront(std::move(l_extra)) && l_extra && *l_extra == 9);

			// Elements never move: pointers survive pushes and pops at both ends.
			const std::unique_ptr<int>* l_kept = &l_ring[2];
			STL_TEST_CHECK(*l_ring.popFront() == 0 && l_ring.pushBack(std::move(l_extra)));
			STL_TEST_CHECK(*l_ring.popFront() == 1 && l_ring.pushFront(std::make_unique<int>(8)));
			STL_TEST_CHECK(l_kept == &l_ring[1] && **l_kept == 2);
		}

		{
			// Pushing its own elements, one at a time and as a run.
			TestAlloc l_alloc;
			Ring<Obj> l_ring(8, Ref(l_alloc));
			for (uint64_t l_i = 0; l_i < 4; ++l_i) STL_TEST_CHECK(l_ring.emplaceBack(l_i));
			STL_TEST_CHECK(l_ring.pushBack(l_ring[1]) && l_ring.pushFront(l_ring[2]) && l_ring[5].m_Value == 1 && l_ring[0].m_Value == 2);
			STL_TEST_CHECK(l_ring.pushBackN(&l_ring[1], 2) && l_ring.isFull() && l_ring[6].m_Value == 0 && l_ring[7].m_Value == 1);
		}
		STL_TEST_CHECK(Obj::s_live == 0);
	}

	void resetImpl(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept {
		(void)ro_Adapter;
	}

	void teardownImpl() noexcept {}

	uint64_t getDeterminismHashImpl() noexcept {
		return 0;
	}
};
