#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <deque>
#include <memory>
#include <vector>

#include <StlBlockDeque.h>

#include "../StlDequeSupport.h"

namespace TestFixture42Checks {
	using namespace StlDequeTest;
	using namespace Stl::Iterable;
	using Ref = Stl::Memory::Allocators::AllocatorRef<TestAlloc>;
	template<typename T>
	using Blocks = Stl::BlockDeque<T, Ref>;

	struct StatelessAlloc final {
		void* allocate(size_t v_Bytes, size_t v_Alignment) noexcept { return _aligned_malloc(v_Bytes, v_Alignment); }
		void deallocate(void* p_Ptr, size_t) noexcept { _aligned_free(p_Ptr); }
	};

	// A type can hold a deque of itself.
	struct Node final {
		int m_Id{ 0 };
		Stl::BlockDeque<Node, StatelessAlloc> m_Kids;
	};

	// Large enough for the 16-slot minimum, so block edges come up often.
	struct Big final {
		uint64_t m_Value;
		uint64_t m_Pad[39];
		Big() = default;
		Big(uint64_t v_Value) noexcept : m_Value(v_Value), m_Pad{} { m_Pad[38] = v_Value; }
	};
	inline uint64_t valueOf(const Big& ro_V) noexcept { return ro_V.m_Pad[38] == ro_V.m_Value ? ro_V.m_Value : ~0ull; }
	using StlDequeTest::valueOf;

	static_assert(Blocks<uint8_t>::blockSize() == 4096 && Blocks<uint64_t>::blockSize() == 512 && Blocks<Pod>::blockSize() == 128 && Blocks<Big>::blockSize() == 16);
	static_assert(BlockLayout<Blocks<int>> && !ContiguousLayout<Blocks<int>> && !RingLayout<Blocks<int>>);
	static_assert(!std::is_copy_constructible_v<Blocks<int>> && std::is_nothrow_move_constructible_v<Blocks<int>> && std::is_nothrow_move_assignable_v<Blocks<int>>);

	template<typename T>
	void same(Blocks<T>& r_Deque, const std::deque<uint64_t>& ro_Model) noexcept {
		STL_TEST_CHECK(r_Deque.size() == ro_Model.size() && r_Deque.at(ro_Model.size()) == nullptr);
		size_t l_seen = 0;
		for (const T& ro_X : Iterate::on<BlockIter>(r_Deque)) {
			STL_TEST_CHECK(valueOf(ro_X) == ro_Model[l_seen] && &ro_X == &r_Deque[l_seen] && &ro_X == r_Deque.at(l_seen));
			++l_seen;
		}
		STL_TEST_CHECK(l_seen == ro_Model.size());
		for (const T& ro_X : Iterate::on<ReverseBlockIter>(std::as_const(r_Deque))) STL_TEST_CHECK(valueOf(ro_X) == ro_Model[--l_seen]);
		STL_TEST_CHECK(l_seen == 0);
	}

	// Random operations against std::deque. Every element's address is recorded when it goes in and must hold until it is popped.
	template<typename T>
	void fuzz(uint64_t v_Seed, bool v_Failing) noexcept {
		TestAlloc l_alloc;
		{
			Rng l_rng(v_Seed);
			Blocks<T> l_deque{ Ref(l_alloc) };
			std::deque<uint64_t> l_model;
			std::deque<const T*> l_where;
			const size_t l_block = l_deque.blockSize();
			std::vector<T> l_out(2 * l_block + 5);
			size_t l_bias = 3, l_side = 0;
			for (int l_i = 0; l_i < 4000; ++l_i) {
				if (l_i % 250 == 0) {
					l_bias = 1 + l_rng.below(6);
					l_side = l_rng.below(4);
				}
				if (v_Failing) l_rng.below(3) == 0 ? l_alloc.failNow() : l_alloc.allow();
				const bool l_push = l_rng.below(7) < l_bias;
				const bool l_back = l_side == 3 ? l_rng.below(2) == 0 : l_side == 2 ? l_push : l_side == 1;
				const size_t l_op = l_rng.below(30);
				if (l_op == 0) {
					const size_t l_n = l_rng.below(2 * l_block + 5);
					std::vector<T> l_src;
					l_src.reserve(l_n);
					for (size_t l_k = 0; l_k < l_n; ++l_k) l_src.emplace_back(l_i * 10000ull + l_k);
					const size_t l_before = l_deque.size();
					if (l_deque.pushBackN(l_src.data(), l_n)) {
						for (size_t l_k = 0; l_k < l_n; ++l_k) {
							l_model.push_back(l_i * 10000ull + l_k);
							l_where.push_back(&l_deque[l_before + l_k]);
						}
					} else STL_TEST_CHECK(v_Failing);
				} else if (l_op == 1) {
					const size_t l_n = l_rng.below(l_out.size());
					const size_t l_got = l_deque.popFrontN(l_out.data(), l_n);
					STL_TEST_CHECK(l_got == (l_n < l_model.size() ? l_n : l_model.size()));
					for (size_t l_k = 0; l_k < l_got; ++l_k) {
						STL_TEST_CHECK(valueOf(l_out[l_k]) == l_model.front());
						l_model.pop_front();
						l_where.pop_front();
					}
				} else if (l_op == 2) {
					if (!l_deque.reserve(l_rng.below(3) * l_block)) STL_TEST_CHECK(v_Failing);
				} else if (l_op == 3 && l_rng.below(10) == 0) {
					l_deque.clear();
					l_model.clear();
					l_where.clear();
				} else if (l_push) {
					const uint64_t l_value = l_rng.next();
					if (l_back ? l_deque.pushBack(T(l_value)) : l_deque.emplaceFront(l_value)) {
						l_back ? l_model.push_back(l_value) : l_model.push_front(l_value);
						l_back ? l_where.push_back(&l_deque.peekBack()) : l_where.push_front(&l_deque.peekFront());
					} else STL_TEST_CHECK(v_Failing);
				} else {
					T l_one{};
					STL_TEST_CHECK((l_back ? l_deque.tryPopBack(l_one) : l_deque.tryPopFront(l_one)) == !l_model.empty());
					if (!l_model.empty()) {
						STL_TEST_CHECK(valueOf(l_one) == (l_back ? l_model.back() : l_model.front()));
						l_back ? l_model.pop_back() : l_model.pop_front();
						l_back ? l_where.pop_back() : l_where.pop_front();
					}
				}
				STL_TEST_CHECK(l_deque.size() == l_model.size() && l_deque.capacity() >= l_model.size());
				if (!l_model.empty()) STL_TEST_CHECK(valueOf(l_deque.peekBack()) == l_model.back() && valueOf(l_deque.peekFront()) == l_model.front());
				if (l_i % 100 == 0) {
					same(l_deque, l_model);
					for (size_t l_k = 0; l_k < l_where.size(); ++l_k) STL_TEST_CHECK(l_where[l_k] == &l_deque[l_k]);
				}
			}

			Blocks<T> l_copy{ Ref(l_alloc) };
			l_alloc.allow();
			STL_TEST_CHECK(l_copy.emplaceBack(5));
			l_alloc.failNow();
			if (l_model.size() > 1) STL_TEST_CHECK(!l_deque.clone(l_copy) && l_copy.size() == 1 && valueOf(l_copy[0]) == 5);
			l_alloc.allow();
			STL_TEST_CHECK(l_deque.clone(l_copy));
			same(l_copy, l_model);
			Blocks<T> l_moved(std::move(l_deque));
			same(l_moved, l_model);
			STL_TEST_CHECK(l_deque.isEmpty() && l_deque.capacity() == 0 && l_deque.emplaceFront(1) && l_deque.size() == 1);
			l_deque = std::move(l_moved);
			same(l_deque, l_model);
			// Elements stay where they are even when the whole deque is moved.
			for (size_t l_k = 0; l_k < l_where.size(); ++l_k) STL_TEST_CHECK(l_where[l_k] == &l_deque[l_k]);
		}
		STL_TEST_CHECK(l_alloc.m_Live == 0 && l_alloc.m_LiveBytes == 0);
	}
}

class TestFixture42 final
	: public Hades::Runtime::IFixture<TestFixture42, Hades::Runtime::NullDeviceAdapter> {
public:
	explicit TestFixture42(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace TestFixture42Checks;

		for (uint64_t l_seed = 1; l_seed <= 8; ++l_seed) {
			for (const bool l_failing : { false, true }) {
				fuzz<Big>(l_seed, l_failing);
				fuzz<uint64_t>(l_seed, l_failing);
				fuzz<Obj>(l_seed, l_failing);
			}
		}
		STL_TEST_CHECK(Obj::s_live == 0);

		TestAlloc l_alloc;
		constexpr size_t BLOCK = Blocks<Big>::blockSize();
		{
			// Back and forth over a block edge, and a steady queue, settle down to no allocations at all.
			Blocks<Big> l_deque{ Ref(l_alloc) };
			STL_TEST_CHECK(l_alloc.m_Calls == 0);
			for (size_t l_i = 0; l_i < BLOCK; ++l_i) STL_UNUSED(l_deque.emplaceBack(l_i));
			STL_UNUSED(l_deque.emplaceBack(1));
			size_t l_calls = l_alloc.m_Calls;
			for (int l_i = 0; l_i < 100; ++l_i) {
				(void)l_deque.popBack();
				STL_UNUSED(l_deque.emplaceBack(1));
			}
			STL_TEST_CHECK(l_alloc.m_Calls == l_calls);
			for (int l_i = 0; l_i < 200; ++l_i) {
				STL_UNUSED(l_deque.emplaceBack(1));
				(void)l_deque.popFront();
			}
			l_calls = l_alloc.m_Calls;
			for (int l_i = 0; l_i < 5000; ++l_i) {
				STL_UNUSED(l_deque.emplaceBack(1));
				(void)l_deque.popFront();
			}
			STL_TEST_CHECK(l_alloc.m_Calls == l_calls);

			// Memory comes back while popping, down to one spare.
			for (int l_i = 0; l_i < 2000; ++l_i) STL_UNUSED(l_deque.emplaceBack(1));
			STL_TEST_CHECK(l_deque.capacity() >= 2000);
			while (!l_deque.isEmpty()) (void)l_deque.popBack();
			STL_TEST_CHECK(l_deque.capacity() == BLOCK);
		}
		{
			// reserve: no allocation up to the count, from either end, wherever in a block the elements start.
			for (const size_t l_n : { size_t{ 1 }, size_t{ 2 }, BLOCK, BLOCK + 1, 5 * BLOCK + 3 }) {
				for (int l_mode = 0; l_mode < 3; ++l_mode) {
					Blocks<Big> l_deque{ Ref(l_alloc) };
					STL_TEST_CHECK(l_deque.reserve(l_n));
					const size_t l_calls = l_alloc.m_Calls;
					Rng l_rng(l_n + l_mode);
					for (int l_i = 0; l_i < 3000; ++l_i) {
						if (l_deque.size() == l_n || (l_i % 700 > 500 && !l_deque.isEmpty())) (void)(l_mode == 1 ? l_deque.popBack() : l_deque.popFront());
						else STL_TEST_CHECK(l_mode == 1 || (l_mode == 2 && l_rng.below(2)) ? l_deque.emplaceFront(l_i) : l_deque.emplaceBack(l_i));
					}
					STL_TEST_CHECK(l_alloc.m_Calls == l_calls);
					l_deque.clear();
					STL_TEST_CHECK(l_deque.capacity() >= l_n && l_deque.reserve(0) && l_deque.capacity() == BLOCK);
				}
			}
		}
		// Fail at each allocation of an operation in turn: a block that arrives without its table entry, or a run of blocks
		// cut short, must leave the deque as it was and lose nothing.
		for (size_t l_start = 0; l_start <= 2 * BLOCK; l_start += BLOCK / 2) {
			for (int l_op = 0; l_op < 4; ++l_op) {
				for (size_t l_allowed = 0;; ++l_allowed) {
					STL_TEST_CHECK(l_allowed < 60);
					bool l_done = false;
					{
						Blocks<Big> l_deque{ Ref(l_alloc) };
						std::deque<uint64_t> l_model;
						for (size_t l_i = 0; l_i < l_start; ++l_i) {
							STL_TEST_CHECK(l_deque.emplaceBack(l_i));
							l_model.push_back(l_i);
						}
						const std::vector<Big> l_src(20 * BLOCK, Big(7));
						l_alloc.m_FailAfter = l_alloc.m_Calls + l_allowed;
						if (l_op == 0) l_done = l_deque.pushBackN(l_src.data(), l_src.size());
						else if (l_op == 1) l_done = l_deque.emplaceBack(7);
						else if (l_op == 2) l_done = l_deque.emplaceFront(7);
						else l_done = l_deque.reserve(20 * BLOCK);
						l_alloc.allow();
						if (l_done && l_op == 0) l_model.insert(l_model.end(), l_src.size(), 7);
						if (l_done && l_op == 1) l_model.push_back(7);
						if (l_done && l_op == 2) l_model.push_front(7);
						same(l_deque, l_model);
						// Still works afterwards.
						STL_TEST_CHECK(l_deque.emplaceBack(8) && l_deque.emplaceFront(9));
						l_model.push_back(8);
						l_model.push_front(9);
						same(l_deque, l_model);
					}
					STL_TEST_CHECK(l_alloc.m_Live == 0 && l_alloc.m_LiveBytes == 0);
					if (l_done) break;
				}
			}
		}
		{
			// Pushing its own elements across block edges; a failed push keeps the caller's object.
			Blocks<Obj> l_deque{ Ref(l_alloc) };
			STL_TEST_CHECK(l_deque.emplaceBack(42) && l_deque.emplaceBack(43));
			for (int l_i = 0; l_i < 600; ++l_i) STL_TEST_CHECK(l_deque.pushBack(l_deque[0]) && l_deque.pushFront(l_deque.peekBack()) && l_deque.pushBackN(&l_deque[0], 1));
			STL_TEST_CHECK(l_deque.size() == 1802 && l_deque.peekFront().m_Value == 42 && l_deque.peekBack().m_Value == 42);

			Blocks<std::unique_ptr<int>> l_owners{ Ref(l_alloc) };
			auto l_extra = std::make_unique<int>(9);
			l_alloc.failNow();
			STL_TEST_CHECK(!l_owners.pushBack(std::move(l_extra)) && !l_owners.pushFront(std::move(l_extra)) && l_extra && l_owners.isEmpty());
			l_alloc.allow();
			STL_TEST_CHECK(l_owners.pushFront(std::move(l_extra)) && *l_owners.popBack() == 9);
		}
		STL_TEST_CHECK(Obj::s_live == 0 && l_alloc.m_Live == 0 && l_alloc.m_LiveBytes == 0);

		Node l_root;
		for (int l_i = 0; l_i < 200; ++l_i) {
			STL_TEST_CHECK(l_root.m_Kids.emplaceBack());
			l_root.m_Kids.peekBack().m_Id = l_i;
			STL_TEST_CHECK(l_root.m_Kids.peekBack().m_Kids.emplaceBack());
		}
		STL_TEST_CHECK(l_root.m_Kids[170].m_Id == 170 && l_root.m_Kids[170].m_Kids.size() == 1);
	}

	void resetImpl(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept {
		(void)ro_Adapter;
	}

	void teardownImpl() noexcept {}

	uint64_t getDeterminismHashImpl() noexcept {
		return 0;
	}
};
