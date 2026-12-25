#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

#include <StlMemAllocator.h>

#include "StlDequeSupport.h"

// Shared checks for the concurrent rings (SpscRing, MpmcRing). Both have the same surface:
// tryPush(args...), tryPop(T&), capacity(), sizeApprox(), isEmptyApprox(), isValid().
namespace StlRingTest {
	using namespace StlDequeTest;
	using Ref = Stl::Memory::Allocators::AllocatorRef<TestAlloc>;

	// Never fails and does not say failure is expected. Thread-safe, so stress runs can use it.
	struct PlainAlloc final {
		void* allocate(size_t v_Bytes, size_t v_Alignment) noexcept { return _aligned_malloc(v_Bytes, v_Alignment); }
		void deallocate(void* p_Ptr, size_t) noexcept { _aligned_free(p_Ptr); }
	};

	template<typename R>
	concept RingSurface = !std::is_copy_constructible_v<R> && !std::is_move_constructible_v<R>
		&& !std::is_copy_assignable_v<R> && !std::is_move_assignable_v<R>;

	// Fill to full, drain to empty, several laps so the counters pass the end of the buffer many times. Values come out in order.
	template<typename T, typename R>
	void fillDrain(R& r_Ring, int v_Laps) noexcept {
		const size_t l_cap = r_Ring.capacity();
		T l_out{};
		STL_TEST_CHECK(!r_Ring.tryPop(l_out) && r_Ring.isEmptyApprox() && r_Ring.sizeApprox() == 0);
		for (int l_lap = 0; l_lap < v_Laps; ++l_lap) {
			for (size_t l_i = 0; l_i < l_cap; ++l_i) {
				STL_TEST_CHECK(r_Ring.tryPush(uint64_t(l_lap) * 1000 + l_i));
				STL_TEST_CHECK(r_Ring.sizeApprox() == l_i + 1);
			}
			STL_TEST_CHECK(!r_Ring.tryPush(uint64_t(~0ull)) && r_Ring.sizeApprox() == l_cap);
			for (size_t l_i = 0; l_i < l_cap; ++l_i) {
				STL_TEST_CHECK(r_Ring.tryPop(l_out) && valueOf(l_out) == uint64_t(l_lap) * 1000 + l_i);
			}
			STL_TEST_CHECK(!r_Ring.tryPop(l_out) && r_Ring.isEmptyApprox());
		}
	}

	// Random interleaving of pushes and pops against a plain counter model.
	template<typename T, typename R>
	void interleave(R& r_Ring, uint64_t v_Seed) noexcept {
		Rng l_rng(v_Seed);
		const size_t l_cap = r_Ring.capacity();
		uint64_t l_pushed = 0;
		uint64_t l_popped = 0;
		T l_out{};
		for (int l_i = 0; l_i < 20000; ++l_i) {
			if (l_rng.below(2) == 0) {
				const bool l_fits = l_pushed - l_popped < l_cap;
				STL_TEST_CHECK(r_Ring.tryPush(l_pushed) == l_fits);
				if (l_fits) ++l_pushed;
			} else {
				const bool l_has = l_pushed != l_popped;
				STL_TEST_CHECK(r_Ring.tryPop(l_out) == l_has);
				if (l_has) STL_TEST_CHECK(valueOf(l_out) == l_popped++);
			}
			STL_TEST_CHECK(r_Ring.sizeApprox() == l_pushed - l_popped);
		}
		while (l_popped != l_pushed) STL_TEST_CHECK(r_Ring.tryPop(l_out) && valueOf(l_out) == l_popped++);
		STL_TEST_CHECK(!r_Ring.tryPop(l_out) && r_Ring.isEmptyApprox());
	}

	// Single-threaded semantics for one ring type template, Ring<T, Alloc>.
	template<template<typename, typename> class Ring>
	void singleThread(size_t v_MinCapacity) noexcept {
		TestAlloc l_alloc;
		{
			// Capacity rounds up to a power of two; one allocation, made in the constructor.
			Ring<uint64_t, Ref> l_ring(5, Ref(l_alloc));
			STL_TEST_CHECK(l_ring.isValid() && l_ring.capacity() == 8 && l_alloc.m_Calls == 1 && l_alloc.m_Live == 1);
			fillDrain<uint64_t>(l_ring, 6);
			interleave<uint64_t>(l_ring, 7);
			STL_TEST_CHECK(l_alloc.m_Calls == 1);
		}
		{
			Ring<uint64_t, Ref> l_ring(1, Ref(l_alloc));
			STL_TEST_CHECK(l_ring.capacity() == v_MinCapacity);
			fillDrain<uint64_t>(l_ring, 4);
		}
		{
			// Non-trivial elements: constructed in place, moved out, destroyed exactly once. Leftovers die with the ring.
			Ring<Obj, Ref> l_ring(16, Ref(l_alloc));
			fillDrain<Obj>(l_ring, 3);
			interleave<Obj>(l_ring, 11);
			for (uint64_t l_i = 0; l_i < 10; ++l_i) STL_TEST_CHECK(l_ring.tryPush(l_i));
			Obj l_out;
			STL_TEST_CHECK(l_ring.tryPop(l_out) && l_out.m_Value == 0);
		}
		STL_TEST_CHECK(Obj::s_live == 0);
		{
			Ring<Pod, Ref> l_ring(32, Ref(l_alloc));
			fillDrain<Pod>(l_ring, 3);
		}
		{
			// Heap-owning elements left inside are released by the destructor (ASan / CRT leak check).
			Ring<std::string, PlainAlloc> l_ring(4);
			STL_TEST_CHECK(l_ring.tryPush(std::string(200, 'x')) && l_ring.tryPush("short") && l_ring.tryPush(size_t{ 3 }, 'y'));
			std::string l_out;
			STL_TEST_CHECK(l_ring.tryPop(l_out) && l_out.size() == 200);
		}
		{
			// Failed allocation: no capacity, every operation refuses, nothing to free.
			l_alloc.failNow();
			Ring<Obj, Ref> l_ring(8, Ref(l_alloc));
			l_alloc.allow();
			Obj l_out;
			STL_TEST_CHECK(!l_ring.isValid() && l_ring.capacity() == 0 && l_ring.sizeApprox() == 0 && l_ring.isEmptyApprox());
			STL_TEST_CHECK(!l_ring.tryPush(uint64_t{ 1 }) && !l_ring.tryPop(l_out));
		}
		STL_TEST_CHECK(Obj::s_live == 0 && l_alloc.m_Live == 0 && l_alloc.m_LiveBytes == 0);
	}

	inline uint64_t tag(uint64_t v_Producer, uint64_t v_Index) noexcept { return (v_Producer << 40) | v_Index; }

	// v_Producers x v_Consumers threads, v_PerProducer values each. Every value must arrive exactly once, and each
	// consumer must see any one producer's values in increasing order (claims are taken in counter order).
	template<typename R>
	void stress(R& r_Ring, unsigned v_Producers, unsigned v_Consumers, uint64_t v_PerProducer) noexcept {
		const uint64_t l_total = uint64_t(v_Producers) * v_PerProducer;
		std::vector<std::atomic<uint8_t>> l_seen(l_total);
		std::atomic<uint64_t> l_popped{ 0 };
		std::atomic<bool> l_orderOk{ true };
		std::atomic<bool> l_rangeOk{ true };
		std::vector<std::thread> l_threads;
		l_threads.reserve(v_Producers + v_Consumers);
		for (unsigned l_p = 0; l_p < v_Producers; ++l_p) {
			l_threads.emplace_back([&r_Ring, l_p, v_PerProducer] {
				for (uint64_t l_i = 0; l_i < v_PerProducer;) {
					if (r_Ring.tryPush(tag(l_p, l_i))) ++l_i;
					else std::this_thread::yield();
				}
			});
		}
		for (unsigned l_c = 0; l_c < v_Consumers; ++l_c) {
			l_threads.emplace_back([&, v_Producers, v_PerProducer] {
				std::vector<int64_t> l_last(v_Producers, -1);
				uint64_t l_v = 0;
				while (l_popped.load(std::memory_order_relaxed) < l_total) {
					if (!r_Ring.tryPop(l_v)) { std::this_thread::yield(); continue; }
					const uint64_t l_p = l_v >> 40;
					const int64_t l_i = int64_t(l_v & ((1ull << 40) - 1));
					if (l_p >= v_Producers || uint64_t(l_i) >= v_PerProducer) { l_rangeOk = false; l_popped.fetch_add(1); continue; }
					if (l_i <= l_last[l_p]) l_orderOk = false;
					l_last[l_p] = l_i;
					l_seen[l_p * v_PerProducer + uint64_t(l_i)].fetch_add(1, std::memory_order_relaxed);
					l_popped.fetch_add(1, std::memory_order_relaxed);
				}
			});
		}
		for (std::thread& r_T : l_threads) r_T.join();
		STL_TEST_CHECK(l_rangeOk.load() && l_orderOk.load());
		for (const std::atomic<uint8_t>& ro_S : l_seen) STL_TEST_CHECK(ro_S.load() == 1);
		uint64_t l_rest = 0;
		STL_TEST_CHECK(r_Ring.isEmptyApprox() && !r_Ring.tryPop(l_rest));
	}
}
