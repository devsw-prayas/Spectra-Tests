#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <StlMpmcRing.h>

#include "../StlRingSupport.h"

namespace TestFixture45Checks {
	using namespace StlRingTest;
	template<typename T, typename A>
	using Mpmc = Stl::MpmcRing<T, A>;
	template<typename T, typename A>
	using MpmcPadded = Stl::MpmcRing<T, A, true>;

	static_assert(RingSurface<Mpmc<int, PlainAlloc>> && RingSurface<MpmcPadded<int, PlainAlloc>>);
	static_assert(alignof(Mpmc<int, PlainAlloc>) == Stl::Core::CACHE_LINE_SIZE && sizeof(Mpmc<int, PlainAlloc>) == 3 * Stl::Core::CACHE_LINE_SIZE);
}

class TestFixture45 final
	: public Hades::Runtime::IFixture<TestFixture45, Hades::Runtime::NullDeviceAdapter> {
public:
	explicit TestFixture45(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace TestFixture45Checks;
		singleThread<Mpmc>(2);
		singleThread<MpmcPadded>(2);
	}

	void resetImpl(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept {
		(void)ro_Adapter;
	}

	void teardownImpl() noexcept {}

	uint64_t getDeterminismHashImpl() noexcept {
		return 0;
	}
};
