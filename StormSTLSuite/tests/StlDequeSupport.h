#pragma once
#include <cstdint>
#include <type_traits>
#include <utility>

#include "StlTestSupport.h"

namespace StlDequeTest {
	// Raw allocator over the CRT heap. Counts what is live and can be told to fail after a number of calls.
	struct TestAlloc final {
		static constexpr bool kFailureExpected = true;

		size_t m_Live{ 0 };
		size_t m_LiveBytes{ 0 };
		size_t m_Calls{ 0 };
		size_t m_FailAfter{ SIZE_MAX };

		void* allocate(size_t v_Bytes, size_t v_Alignment) noexcept {
			if (m_Calls >= m_FailAfter) return nullptr;
			++m_Calls;
			++m_Live;
			m_LiveBytes += v_Bytes;
			void* l_ptr = _aligned_malloc(v_Bytes, v_Alignment);
			std::memset(l_ptr, 0xDD, v_Bytes);
			return l_ptr;
		}

		void deallocate(void* p_Ptr, size_t v_Bytes) noexcept {
			STL_TEST_CHECK(m_Live > 0 && m_LiveBytes >= v_Bytes);
			--m_Live;
			m_LiveBytes -= v_Bytes;
			std::memset(p_Ptr, 0xEE, v_Bytes);
			_aligned_free(p_Ptr);
		}

		void failNow() noexcept { m_FailAfter = 0; }
		void allow() noexcept { m_FailAfter = SIZE_MAX; }
	};

	struct Pod final {
		uint64_t m_Value;
		uint32_t m_Extra[3];
		Pod() = default;
		Pod(uint64_t v_Value) noexcept : m_Value(v_Value), m_Extra{ uint32_t(v_Value), 1, 2 } {}
	};

	// Knows its own address, so a byte copy, a missed destroy or a double destroy is caught.
	struct Obj final {
		static inline long long s_live = 0;
		static inline long long s_moves = 0;

		const Obj* m_Self;
		uint64_t m_Value;

		Obj() noexcept : Obj(0) {}
		Obj(uint64_t v_Value) noexcept : m_Self(this), m_Value(v_Value) { ++s_live; }
		Obj(const Obj& ro_Other) noexcept : m_Self(this), m_Value(ro_Other.m_Value) {
			STL_TEST_CHECK(ro_Other.m_Self == &ro_Other);
			++s_live;
		}
		Obj(Obj&& r_Other) noexcept : m_Self(this), m_Value(std::exchange(r_Other.m_Value, ~0ull)) {
			STL_TEST_CHECK(r_Other.m_Self == &r_Other);
			++s_live;
			++s_moves;
		}
		Obj& operator=(const Obj& ro_Other) noexcept {
			STL_TEST_CHECK(m_Self == this && ro_Other.m_Self == &ro_Other);
			m_Value = ro_Other.m_Value;
			return *this;
		}
		Obj& operator=(Obj&& r_Other) noexcept {
			STL_TEST_CHECK(m_Self == this && r_Other.m_Self == &r_Other);
			m_Value = std::exchange(r_Other.m_Value, ~0ull);
			return *this;
		}
		~Obj() {
			STL_TEST_CHECK(m_Self == this);
			m_Self = nullptr;
			--s_live;
		}
	};

	inline uint64_t valueOf(uint64_t v_V) noexcept { return v_V; }
	inline uint64_t valueOf(const Pod& ro_V) noexcept { return ro_V.m_Extra[2] == 2 && ro_V.m_Extra[0] == uint32_t(ro_V.m_Value) ? ro_V.m_Value : ~0ull; }
	inline uint64_t valueOf(const Obj& ro_V) noexcept { STL_TEST_CHECK(ro_V.m_Self == &ro_V); return ro_V.m_Value; }

	struct Rng final {
		uint64_t m_State;
		explicit Rng(uint64_t v_Seed) noexcept : m_State(v_Seed * 0x9E3779B97F4A7C15ull + 1) {}
		uint64_t next() noexcept {
			m_State ^= m_State << 13;
			m_State ^= m_State >> 7;
			m_State ^= m_State << 17;
			return m_State >> 11;
		}
		size_t below(size_t v_N) noexcept { return size_t(next() % v_N); }
	};
}
