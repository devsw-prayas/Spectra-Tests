#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <StlSpscRing.h>

#include "../StlRingSupport.h"

namespace TestFixture46Checks {
	using namespace StlRingTest;

}

class TestFixture46 final
	: public Hades::Runtime::IFixture<TestFixture46, Hades::Runtime::NullDeviceAdapter> {
public:
	explicit TestFixture46(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace TestFixture46Checks;
		// Small rings force the full/empty paths constantly; a big one mostly exercises the cached-counter fast path.
		{
			Stl::SpscRing<uint64_t, PlainAlloc> l_ring(2);
			stress(l_ring, 1, 1, 300000);
		}
		{
			Stl::SpscRing<uint64_t, PlainAlloc> l_ring(1024);
			stress(l_ring, 1, 1, 2000000);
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
