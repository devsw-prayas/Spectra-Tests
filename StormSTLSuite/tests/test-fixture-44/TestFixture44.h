#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <StlSpscRing.h>

#include "../StlRingSupport.h"

namespace TestFixture44Checks {
	using namespace StlRingTest;
	template<typename T, typename A>
	using Spsc = Stl::SpscRing<T, A>;

	static_assert(RingSurface<Spsc<int, PlainAlloc>>);
	// Producer and consumer counters on their own cache lines: cold line + producer line + consumer line.
	static_assert(alignof(Spsc<int, PlainAlloc>) == Stl::Core::CACHE_LINE_SIZE && sizeof(Spsc<int, PlainAlloc>) == 3 * Stl::Core::CACHE_LINE_SIZE);
}

class TestFixture44 final
	: public Hades::Runtime::IFixture<TestFixture44, Hades::Runtime::NullDeviceAdapter> {
public:
	explicit TestFixture44(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace TestFixture44Checks;
		singleThread<Spsc>(1);
	}

	void resetImpl(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept {
		(void)ro_Adapter;
	}

	void teardownImpl() noexcept {}

	uint64_t getDeterminismHashImpl() noexcept {
		return 0;
	}
};
