#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <StlMpmcRing.h>

#include "../StlRingSupport.h"

namespace TestFixture47Checks {
	using namespace StlRingTest;

}

class TestFixture47 final
	: public Hades::Runtime::IFixture<TestFixture47, Hades::Runtime::NullDeviceAdapter> {
public:
	explicit TestFixture47(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace TestFixture47Checks;
		{
			Stl::MpmcRing<uint64_t, PlainAlloc> l_ring(2);
			stress(l_ring, 4, 4, 50000);
		}
		{
			Stl::MpmcRing<uint64_t, PlainAlloc> l_ring(256);
			stress(l_ring, 4, 4, 300000);
		}
		{
			Stl::MpmcRing<uint64_t, PlainAlloc, true> l_ring(256);
			stress(l_ring, 4, 4, 300000);
		}
		{
			// Lopsided: many producers into one consumer, and the reverse.
			Stl::MpmcRing<uint64_t, PlainAlloc> l_ring(64);
			stress(l_ring, 7, 1, 50000);
			stress(l_ring, 1, 7, 300000);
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
