#pragma once
#include <Fixture.h>

#include <HadesAdapters.h>
#include <HadesChrono.h>
#include <HadesHash.h>

#include <deque>
#include <memory>

#include <StlBlockDeque.h>
#include <StlDequeAdapters.h>
#include <StlRingDeque.h>

#include "../StlDequeSupport.h"

namespace TestFixture43Checks {
	using namespace StlDequeTest;
	using namespace Stl;
	using namespace Stl::Iterable;
	using Ref = Stl::Memory::Allocators::AllocatorRef<TestAlloc>;
	using Flat = UnboundedDeque<Obj, Ref>;
	using Ring = RingDeque<Obj, Ref>;
	using Block = BlockDeque<Obj, Ref>;

	// The adapters add nothing in size, and a view is one pointer.
	static_assert(sizeof(Stack<Obj, Ref>) == sizeof(Flat) && sizeof(Queue<Obj, Ref>) == sizeof(Flat));
	static_assert(sizeof(StackView<Ring>) == sizeof(void*) && sizeof(QueueView<Block>) == sizeof(void*));

	// Owners move, views copy.
	static_assert(!std::is_copy_constructible_v<Stack<Obj, Ref>> && std::is_nothrow_move_constructible_v<Stack<Obj, Ref>>);
	static_assert(std::is_trivially_copyable_v<QueueView<Flat>>);
	static_assert(std::is_constructible_v<StackView<Flat>, Flat&> && !std::is_constructible_v<StackView<Flat>, Flat&&>);
	static_assert(std::is_constructible_v<Stack<Obj, Ref>, Flat&&> && !std::is_constructible_v<Stack<Obj, Ref>, Flat&>);
	static_assert(DequeType<Flat> && DequeType<Ring> && DequeType<Block> && DequeType<DequeRef<Ring>> && !DequeType<int> && !DequeType<Stack<Obj, Ref>>);

	// Each adapter shows its own end only, and extras follow the deque underneath.
	template<typename S> concept HasPushFront = requires(S& r_S) { r_S.pushFront(Obj(1)); };
	template<typename S> concept HasReserve = requires(S& r_S) { r_S.reserve(size_t{ 1 }); };
	template<typename S> concept HasIsFull = requires(S& r_S) { r_S.isFull(); };
	template<typename S> concept HasClear = requires(S& r_S) { r_S.clear(); };
	static_assert(!HasPushFront<Stack<Obj, Ref>> && !HasPushFront<Queue<Obj, Ref>>);
	static_assert(HasReserve<Stack<Obj, Ref>> && !HasReserve<StackAdapter<Ring>> && !HasReserve<StackView<Flat>>);
	static_assert(HasIsFull<QueueAdapter<Ring>> && !HasIsFull<Queue<Obj, Ref>> && !HasClear<QueueView<Flat>>);

	template<template<typename> class Fwd, template<typename> class Rev, typename S>
	void walk(S& r_S, const std::deque<uint64_t>& ro_Model) noexcept {
		size_t l_seen = 0;
		for (const Obj& ro_X : Iterate::on<Fwd>(r_S)) STL_TEST_CHECK(valueOf(ro_X) == ro_Model[l_seen++]);
		STL_TEST_CHECK(l_seen == ro_Model.size());
		for (const Obj& ro_X : Iterate::on<Rev>(std::as_const(r_S))) STL_TEST_CHECK(valueOf(ro_X) == ro_Model[--l_seen]);
		STL_TEST_CHECK(l_seen == 0);
		static_assert(std::is_same_v<decltype(*Iterate::on<Fwd>(std::as_const(r_S))), const Obj&>);
	}

	// One script for a stack and a queue, whatever is underneath and whether owned or viewed.
	template<template<typename> class Fwd, template<typename> class Rev, typename S>
	void runStack(S& r_Stack) noexcept {
		std::deque<uint64_t> l_model;
		Rng l_rng(3);
		for (int l_i = 0; l_i < 3000; ++l_i) {
			if (l_rng.below(100) < (l_i / 500 % 2 ? 40u : 60u) && l_model.size() < 500) {
				STL_TEST_CHECK(l_i & 1 ? r_Stack.push(Obj(l_i)) : r_Stack.emplace(l_i));
				l_model.push_back(l_i);
			} else {
				Obj l_out;
				STL_TEST_CHECK(r_Stack.tryPop(l_out) == !l_model.empty());
				if (!l_model.empty()) {
					STL_TEST_CHECK(l_out.m_Value == l_model.back());
					l_model.pop_back();
				}
			}
			STL_TEST_CHECK(r_Stack.size() == l_model.size() && r_Stack.isEmpty() == l_model.empty());
			if (!l_model.empty()) STL_TEST_CHECK(r_Stack.top().m_Value == l_model.back() && std::as_const(r_Stack).top().m_Value == l_model.back());
			if (l_i % 50 == 0) walk<Fwd, Rev>(r_Stack, l_model);
		}
		while (!r_Stack.isEmpty()) {
			STL_TEST_CHECK(r_Stack.pop().m_Value == l_model.back());
			l_model.pop_back();
		}
	}

	template<template<typename> class Fwd, template<typename> class Rev, typename Q>
	void runQueue(Q& r_Queue) noexcept {
		std::deque<uint64_t> l_model;
		Rng l_rng(4);
		for (int l_i = 0; l_i < 3000; ++l_i) {
			if (l_rng.below(100) < (l_i / 500 % 2 ? 40u : 60u) && l_model.size() < 500) {
				STL_TEST_CHECK(l_i & 1 ? r_Queue.enqueue(Obj(l_i)) : r_Queue.emplace(l_i));
				l_model.push_back(l_i);
			} else {
				Obj l_out;
				STL_TEST_CHECK(r_Queue.tryDequeue(l_out) == !l_model.empty());
				if (!l_model.empty()) {
					STL_TEST_CHECK(l_out.m_Value == l_model.front());
					l_model.pop_front();
				}
			}
			STL_TEST_CHECK(r_Queue.size() == l_model.size() && r_Queue.isEmpty() == l_model.empty());
			if (!l_model.empty()) STL_TEST_CHECK(r_Queue.peekFront().m_Value == l_model.front() && std::as_const(r_Queue).peekFront().m_Value == l_model.front());
			if (l_i % 50 == 0) walk<Fwd, Rev>(r_Queue, l_model);
		}
		while (!r_Queue.isEmpty()) {
			STL_TEST_CHECK(r_Queue.dequeue().m_Value == l_model.front());
			l_model.pop_front();
		}
	}

	template<template<typename> class Fwd, template<typename> class Rev, typename D, typename... Args>
	void runAll(Args... v_Args) noexcept {
		StackAdapter<D> l_stack(v_Args...);
		runStack<Fwd, Rev>(l_stack);
		QueueAdapter<D> l_queue(v_Args...);
		runQueue<Fwd, Rev>(l_queue);
		D l_deque(v_Args...);
		StackView<D> l_stackView(l_deque);
		runStack<Fwd, Rev>(l_stackView);
		QueueView<D> l_queueView(l_deque);
		runQueue<Fwd, Rev>(l_queueView);
	}
}

class TestFixture43 final
	: public Hades::Runtime::IFixture<TestFixture43, Hades::Runtime::NullDeviceAdapter> {
public:
	explicit TestFixture43(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept
		: IFixture(ro_Adapter) {
	}

	void startupImpl() noexcept {}

	void executeImpl() noexcept {
		using namespace TestFixture43Checks;

		TestAlloc l_alloc;
		runAll<ContiguousIter, ReverseContiguousIter, Flat>(Ref(l_alloc));
		runAll<RingIter, ReverseRingIter, Ring>(size_t{ 500 }, Ref(l_alloc));
		runAll<BlockIter, ReverseBlockIter, Block>(Ref(l_alloc));

		{
			// Views and the deque see each other's changes, and copies of a view are the same view.
			Ring l_ring(4, Ref(l_alloc));
			QueueView<Ring> l_queue(l_ring);
			QueueView<Ring> l_copy = l_queue;
			StackView<Ring> l_stack(l_ring);
			STL_TEST_CHECK(l_queue.emplace(1) && l_copy.emplace(2) && l_ring.emplaceBack(3) && l_stack.emplace(4));
			STL_TEST_CHECK(!l_queue.emplace(5) && !l_stack.emplace(5) && l_ring.isFull());
			STL_TEST_CHECK(l_stack.pop().m_Value == 4 && l_copy.dequeue().m_Value == 1 && l_queue.peekFront().m_Value == 2 && l_ring.size() == 2);
			l_queue.peekFront().m_Value = 20;
			STL_TEST_CHECK(l_ring[0].m_Value == 20);
		}
		{
			// A deque used from both ends moves into a stack as is; clone, reserve, clear and move pass through.
			Flat l_deque{ Ref(l_alloc) };
			for (uint64_t l_i = 0; l_i < 20; ++l_i) STL_TEST_CHECK(l_i & 1 ? l_deque.emplaceBack(l_i) : l_deque.emplaceFront(l_i));
			Stack<Obj, Ref> l_stack(std::move(l_deque));
			STL_TEST_CHECK(l_deque.isEmpty() && l_stack.size() == 20 && l_stack.top().m_Value == 19);
			Stack<Obj, Ref> l_other{ Ref(l_alloc) };
			STL_TEST_CHECK(l_stack.clone(l_other) && l_other.size() == 20 && l_other.pop().m_Value == 19 && l_stack.size() == 20);
			STL_TEST_CHECK(l_other.reserve(100) && l_other.capacity() >= 100);
			l_other.clear();
			STL_TEST_CHECK(l_other.isEmpty() && l_other.capacity() >= 100);
			l_other = std::move(l_stack);
			STL_TEST_CHECK(l_other.size() == 20 && l_stack.isEmpty());
		}
		STL_TEST_CHECK(Obj::s_live == 0 && l_alloc.m_Live == 0 && l_alloc.m_LiveBytes == 0);
	}

	void resetImpl(Hades::Runtime::NullDeviceAdapter& ro_Adapter) noexcept {
		(void)ro_Adapter;
	}

	void teardownImpl() noexcept {}

	uint64_t getDeterminismHashImpl() noexcept {
		return 0;
	}
};
