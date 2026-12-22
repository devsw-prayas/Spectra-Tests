#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <StlMemAllocator.h>

#include <type_traits>

#include "../StlTestSupport.h"

namespace TestFixture37Checks {
	using namespace Stl::Memory::Allocators;

	struct RawAlloc final {
		size_t m_Allocs{ 0 };
		size_t m_Bytes{ 0 };
		size_t m_Alignment{ 0 };
		bool m_Fail{ false };

		void* allocate(size_t v_Bytes, size_t v_Alignment) noexcept {
			if (m_Fail) return nullptr;
			++m_Allocs;
			m_Bytes += v_Bytes;
			m_Alignment = v_Alignment;
			return _aligned_malloc(v_Bytes, v_Alignment);
		}
		void deallocate(void* p_Ptr, size_t v_Bytes) noexcept {
			--m_Allocs;
			m_Bytes -= v_Bytes;
			_aligned_free(p_Ptr);
		}
	};

	struct TypedAlloc final {
		int m_Slots[8]{};
		int* allocate(size_t v_Count) noexcept { return v_Count <= 8 ? m_Slots : nullptr; }
		void deallocate(int*, size_t) noexcept {}
	};

	struct Bounded final { static constexpr bool kFailureExpected = true; };
	struct NotBounded final { static constexpr bool kFailureExpected = false; };

	static_assert(IsFailureExpected<Bounded> && !IsFailureExpected<NotBounded> && !IsFailureExpected<RawAlloc>);
	static_assert(AllocatorRef<Bounded>::kFailureExpected && !AllocatorRef<RawAlloc>::kFailureExpected);
	static_assert(IsFailureExpected<AllocatorRef<Bounded>>);

	static_assert(sizeof(AllocatorRef<RawAlloc>) == sizeof(void*));
	static_assert(std::is_trivially_copyable_v<AllocatorRef<RawAlloc>>);
	static_assert(std::is_constructible_v<AllocatorRef<RawAlloc>, RawAlloc&>);
	static_assert(!std::is_constructible_v<AllocatorRef<RawAlloc>, RawAlloc&&>);

	// Only what the allocator itself offers is forwarded.
	template<typename A>
	concept HasRaw = requires(A& r_A) { r_A.allocate(size_t{ 1 }, size_t{ 1 }); };
	template<typename A>
	concept HasSized = requires(A& r_A) { r_A.allocate(size_t{ 1 }); };
	static_assert(HasRaw<AllocatorRef<RawAlloc>> && !HasSized<AllocatorRef<RawAlloc>>);
	static_assert(!HasRaw<AllocatorRef<TypedAlloc>> && HasSized<AllocatorRef<TypedAlloc>>);
	static_assert(std::is_same_v<decltype(std::declval<AllocatorRef<TypedAlloc>&>().allocate(size_t{ 1 })), int*>);
}

class TestFixture37 final
	: public Hades::Runtime::IFixture<TestFixture37, Hades::Runtime::NullDeviceAdapter> {
public:
	explicit TestFixture37(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace TestFixture37Checks;

		// Two copies drive the same allocator.
		RawAlloc l_alloc;
		AllocatorRef<RawAlloc> l_first(l_alloc);
		AllocatorRef<RawAlloc> l_second = l_first;
		STL_TEST_CHECK(&l_first.get() == &l_alloc && &l_second.get() == &l_alloc);

		void* l_a = l_first.allocate(100, 64);
		void* l_b = l_second.allocate(28, 16);
		STL_TEST_CHECK(l_a && l_b && l_alloc.m_Allocs == 2 && l_alloc.m_Bytes == 128 && l_alloc.m_Alignment == 16);

		// Either one can free what the other allocated.
		l_second.deallocate(l_a, 100);
		l_first.deallocate(l_b, 28);
		STL_TEST_CHECK(l_alloc.m_Allocs == 0 && l_alloc.m_Bytes == 0);

		// Failure passes through.
		l_alloc.m_Fail = true;
		STL_TEST_CHECK(l_first.allocate(8, 8) == nullptr);

		TypedAlloc l_typed;
		AllocatorRef<TypedAlloc> l_ref(l_typed);
		STL_TEST_CHECK(l_ref.allocate(4) == l_typed.m_Slots && l_ref.allocate(9) == nullptr);
	}

	void resetImpl(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept {
		(void)ro_Adapter;
	}

	void teardownImpl() noexcept {}

	uint64_t getDeterminismHashImpl() noexcept {
		return 0;
	}
};
