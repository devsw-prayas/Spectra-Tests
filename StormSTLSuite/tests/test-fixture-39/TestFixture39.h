#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <deque>

#include <StlUnboundedDeque.h>

#include "../StlDequeSupport.h"

namespace TestFixture39Checks {
	using namespace StlDequeTest;
	using Ref = Stl::Memory::Allocators::AllocatorRef<TestAlloc>;

	template<typename T>
	void same(const Stl::UnboundedDeque<T, Ref>& ro_Deque, const std::deque<uint64_t>& ro_Model) noexcept {
		STL_TEST_CHECK(ro_Deque.size() == ro_Model.size() && ro_Deque.isEmpty() == ro_Model.empty());
		for (size_t l_i = 0; l_i < ro_Model.size(); ++l_i) STL_TEST_CHECK(valueOf(ro_Deque[l_i]) == ro_Model[l_i]);
	}

	// Random operations against std::deque. With v_Failing, allocations fail at random and a failed push must change nothing.
	template<typename T>
	void fuzz(uint64_t v_Seed, bool v_Failing) noexcept {
		TestAlloc l_alloc;
		{
			Rng l_rng(v_Seed);
			Stl::UnboundedDeque<T, Ref> l_deque{ Ref(l_alloc) };
			std::deque<uint64_t> l_model;
			size_t l_pushBias = 3, l_side = 0;
			for (int l_i = 0; l_i < 6000; ++l_i) {
				if (l_i % 500 == 0) {
					l_pushBias = 1 + l_rng.below(6);
					l_side = l_rng.below(4);
				}
				if (v_Failing) l_rng.below(3) == 0 ? l_alloc.failNow() : l_alloc.allow();
				const bool l_push = l_rng.below(7) < l_pushBias;
				const bool l_back = l_side == 3 ? l_rng.below(2) == 0 : l_side == 2 ? l_push : l_side == 1;
				const uint64_t l_value = l_rng.next();
				const size_t l_op = l_rng.below(40);
				if (l_op == 0) {
					uint64_t l_vals[40];
					const size_t l_n = l_rng.below(41);
					for (size_t l_k = 0; l_k < l_n; ++l_k) l_vals[l_k] = l_rng.next();
					std::deque<T> l_tmp(l_vals, l_vals + l_n);
					GuardedBuffer l_raw;
					l_raw.allocate(40 * sizeof(T));
					T* l_src = reinterpret_cast<T*>(l_raw.data());
					for (size_t l_k = 0; l_k < l_n; ++l_k) ::new (static_cast<void*>(l_src + l_k)) T(l_vals[l_k]);
					if (l_deque.pushBackN(l_src, l_n)) l_model.insert(l_model.end(), l_vals, l_vals + l_n);
					else STL_TEST_CHECK(v_Failing);
					for (size_t l_k = 0; l_k < l_n; ++l_k) l_src[l_k].~T();
				} else if (l_op == 1) {
					T l_out[30];
					const size_t l_n = l_rng.below(31);
					const size_t l_got = l_deque.popFrontN(l_out, l_n);
					STL_TEST_CHECK(l_got == (l_n < l_model.size() ? l_n : l_model.size()));
					for (size_t l_k = 0; l_k < l_got; ++l_k) {
						STL_TEST_CHECK(valueOf(l_out[l_k]) == l_model.front());
						l_model.pop_front();
					}
				} else if (l_op == 2) {
					const size_t l_n = l_rng.below(3) * 60;
					if (!l_deque.reserve(l_n)) STL_TEST_CHECK(v_Failing);
				} else if (l_op == 3 && l_rng.below(10) == 0) {
					l_deque.clear();
					l_model.clear();
				} else if (l_push) {
					const bool l_ok = l_back ? l_deque.pushBack(T(l_value)) : l_deque.emplaceFront(l_value);
					if (l_ok) l_back ? l_model.push_back(l_value) : l_model.push_front(l_value);
					else STL_TEST_CHECK(v_Failing);
				} else {
					T l_out{};
					const bool l_ok = l_back ? l_deque.tryPopBack(l_out) : l_deque.tryPopFront(l_out);
					STL_TEST_CHECK(l_ok == !l_model.empty());
					if (l_ok) {
						STL_TEST_CHECK(valueOf(l_out) == (l_back ? l_model.back() : l_model.front()));
						l_back ? l_model.pop_back() : l_model.pop_front();
					}
				}
				STL_TEST_CHECK(l_deque.size() == l_model.size());
				if (!l_model.empty()) STL_TEST_CHECK(valueOf(l_deque.peekBack()) == l_model.back() && valueOf(l_deque.peekFront()) == l_model.front());
				STL_TEST_CHECK(l_alloc.m_Live <= 1 && l_alloc.m_LiveBytes == l_deque.capacity() * sizeof(T));
				if (l_i % 64 == 0) same(l_deque, l_model);
			}
			same(l_deque, l_model);
		}
		STL_TEST_CHECK(l_alloc.m_Live == 0 && l_alloc.m_LiveBytes == 0);
	}
}

class TestFixture39 final
	: public Hades::Runtime::IFixture<TestFixture39, Hades::Runtime::NullDeviceAdapter> {
public:
	explicit TestFixture39(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace TestFixture39Checks;
		for (uint64_t l_seed = 1; l_seed <= 25; ++l_seed) {
			for (const bool l_failing : { false, true }) {
				fuzz<uint64_t>(l_seed, l_failing);
				fuzz<Pod>(l_seed, l_failing);
				fuzz<Obj>(l_seed, l_failing);
			}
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
