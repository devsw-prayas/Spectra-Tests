#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <StlElemOps.h>

#include <type_traits>
#include <utility>

#include "../StlTestSupport.h"

namespace TestFixture36Checks {
	using namespace Stl::Core;

	struct Vec3 final {
		float m_X, m_Y, m_Z;
	};

	// Checks its own address on every special member, so a byte copy or a double destroy is caught.
	struct Tracked final {
		static inline long long s_live = 0;
		static inline long long s_moves = 0;
		static inline long long s_copies = 0;

		const Tracked* m_Self;
		uint64_t m_Value;

		explicit Tracked(uint64_t v_Value) noexcept : m_Self(this), m_Value(v_Value) { ++s_live; }
		Tracked(const Tracked& ro_Other) noexcept : m_Self(this), m_Value(ro_Other.m_Value) {
			STL_TEST_CHECK(ro_Other.m_Self == &ro_Other);
			++s_live;
			++s_copies;
		}
		Tracked(Tracked&& r_Other) noexcept : m_Self(this), m_Value(r_Other.m_Value) {
			STL_TEST_CHECK(r_Other.m_Self == &r_Other);
			r_Other.m_Value = ~0ull;
			++s_live;
			++s_moves;
		}
		~Tracked() {
			STL_TEST_CHECK(m_Self == this);
			m_Self = nullptr;
			--s_live;
		}
	};

	// Not trivially copyable, but opted into byte relocation; its move constructor must never run.
	struct Relocatable final {
		static inline long long s_moves = 0;
		static inline long long s_destroyed = 0;
		uint64_t m_Value;

		explicit Relocatable(uint64_t v_Value) noexcept : m_Value(v_Value) {}
		Relocatable(Relocatable&& r_Other) noexcept : m_Value(r_Other.m_Value) { ++s_moves; }
		~Relocatable() { ++s_destroyed; }
	};
}

template<>
struct Stl::Core::IsTriviallyRelocatable<TestFixture36Checks::Relocatable> : std::true_type {};

namespace TestFixture36Checks {
	static_assert(std::is_same_v<ElemOps<int>, ValOps<int>>);
	static_assert(std::is_same_v<ElemOps<Vec3>, ValOps<Vec3>>);
	static_assert(std::is_same_v<ElemOps<Tracked>, ObjOps<Tracked>>);
	static_assert(std::is_same_v<ElemOps<Relocatable>, ObjOps<Relocatable>>);

	template<typename T>
	T make(uint64_t v_I) noexcept {
		if constexpr (std::is_same_v<T, Vec3>) return Vec3{ float(v_I), float(v_I) + 0.25f, float(v_I) + 0.5f };
		else return T(v_I * 7 + 1);
	}

	template<typename T>
	bool matches(const T& ro_Elem, uint64_t v_I) noexcept {
		if constexpr (std::is_same_v<T, Vec3>) return ro_Elem.m_X == float(v_I) && ro_Elem.m_Y == float(v_I) + 0.25f && ro_Elem.m_Z == float(v_I) + 0.5f;
		else if constexpr (std::is_arithmetic_v<T>) return ro_Elem == T(v_I * 7 + 1);
		else return ro_Elem.m_Value == v_I * 7 + 1;
	}

	template<typename T>
	class RawSlots final {
		GuardedBuffer m_buffer;

	public:
		explicit RawSlots(size_t v_Count) noexcept { m_buffer.allocate(v_Count * sizeof(T)); }
		T* at(size_t v_I) noexcept { return reinterpret_cast<T*>(m_buffer.data(v_I * sizeof(T))); }
		bool intact() const noexcept { return m_buffer.canariesIntact(); }
	};

	template<typename T>
	void build(T* p_Dst, size_t v_Count) noexcept {
		for (size_t l_i = 0; l_i < v_Count; ++l_i) ::new (static_cast<void*>(p_Dst + l_i)) T(make<T>(l_i));
	}

	template<typename T>
	void verify(const T* p_Ptr, size_t v_Count) noexcept {
		for (size_t l_i = 0; l_i < v_Count; ++l_i) STL_TEST_CHECK(matches(p_Ptr[l_i], l_i));
	}

	inline constexpr size_t COUNTS[]{ 0, 1, 2, 3, 7, 16, 33, 100, 1000 };
	inline constexpr size_t DISTANCES[]{ 0, 1, 2, 5, 16, 99, 1500 };

	template<typename T>
	void checkMoves() noexcept {
		using Ops = ElemOps<T>;
		for (const size_t l_count : COUNTS) {
			{
				RawSlots<T> l_src(l_count), l_dst(l_count);
				build(l_src.at(0), l_count);
				Ops::relocate(l_dst.at(0), l_src.at(0), l_count);
				verify(l_dst.at(0), l_count);
				STL_TEST_CHECK(l_src.intact() && l_dst.intact());
				Ops::destroy(l_dst.at(0), l_count);
			}
			for (const size_t l_distance : DISTANCES) {
				RawSlots<T> l_buf(l_count + l_distance);
				build(l_buf.at(l_distance), l_count);
				Ops::shift(l_buf.at(0), l_buf.at(l_distance), l_count);
				verify(l_buf.at(0), l_count);
				Ops::shift(l_buf.at(l_distance), l_buf.at(0), l_count);
				verify(l_buf.at(l_distance), l_count);
				STL_TEST_CHECK(l_buf.intact());
				Ops::destroy(l_buf.at(l_distance), l_count);
			}
		}
		Ops::relocate(nullptr, nullptr, 0);
		Ops::shift(nullptr, nullptr, 0);
		Ops::destroy(nullptr, 0);
	}

	template<typename T>
	void checkCopy() noexcept {
		using Ops = ElemOps<T>;
		for (const size_t l_count : COUNTS) {
			RawSlots<T> l_src(l_count), l_dst(l_count);
			build(l_src.at(0), l_count);
			Ops::copy(l_dst.at(0), l_src.at(0), l_count);
			verify(l_src.at(0), l_count);
			verify(l_dst.at(0), l_count);
			STL_TEST_CHECK(l_dst.intact());
			Ops::destroy(l_src.at(0), l_count);
			Ops::destroy(l_dst.at(0), l_count);
		}
		Ops::copy(nullptr, nullptr, 0);
	}
}

class TestFixture36 final
	: public Hades::Runtime::IFixture<TestFixture36, Hades::Runtime::NullDeviceAdapter> {
public:
	explicit TestFixture36(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace TestFixture36Checks;

		checkMoves<uint8_t>();
		checkMoves<int>();
		checkMoves<Vec3>();
		checkMoves<Tracked>();
		checkMoves<Relocatable>();
		checkCopy<uint8_t>();
		checkCopy<int>();
		checkCopy<Vec3>();
		checkCopy<Tracked>();

		// Every element built was destroyed exactly once.
		STL_TEST_CHECK(Tracked::s_live == 0);
		STL_TEST_CHECK(Tracked::s_moves > 0 && Tracked::s_copies > 0);
		STL_TEST_CHECK(Relocatable::s_destroyed > 0);

		// Relocating an opted-in type runs neither its move constructor nor its destructor.
		{
			RawSlots<Relocatable> l_src(10), l_dst(20);
			for (size_t l_i = 0; l_i < 10; ++l_i) ::new (static_cast<void*>(l_src.at(l_i))) Relocatable(l_i * 7 + 1);
			const long long l_moves = Relocatable::s_moves;
			const long long l_destroyed = Relocatable::s_destroyed;
			ElemOps<Relocatable>::relocate(l_dst.at(0), l_src.at(0), 10);
			ElemOps<Relocatable>::shift(l_dst.at(3), l_dst.at(0), 10);
			STL_TEST_CHECK(Relocatable::s_moves == l_moves && Relocatable::s_destroyed == l_destroyed);
			verify(l_dst.at(3), 10);
			ElemOps<Relocatable>::destroy(l_dst.at(3), 10);
			STL_TEST_CHECK(Relocatable::s_destroyed == l_destroyed + 10);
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
