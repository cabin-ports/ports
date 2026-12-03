#include <q/blocking_dispatcher.hpp>
#include <q/execution_context.hpp>
#include <q/promise.hpp>
#include <q/threadpool.hpp>

#include <atomic>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); return 1; } } while (0)

int main()
{
	std::shared_ptr<q::blocking_dispatcher> bd;
	std::shared_ptr<q::queue> queue;
	std::shared_ptr<q::threadpool> tp;
	std::shared_ptr<q::queue> tp_queue;

	std::tie(bd, queue) = q::make_event_dispatcher_and_queue<
		q::blocking_dispatcher, q::direct_scheduler>("main");
	std::tie(tp, tp_queue) = q::make_event_dispatcher_and_queue<
		q::threadpool, q::direct_scheduler>("pool", queue, 2);

	int chain = 0;
	std::string failed;
	int recovered = 0;
	int all_sum = 0;
	std::size_t vec_count = 0;
	std::atomic<int> pool_runs(0);

	q::with(queue, 5)
	.then([&](int v) { chain = v * 2; return chain + 1; })
	.then([&](int v) { chain += v; })
	.then([&]() -> int { throw std::runtime_error("boom"); })
	.then([&](int v) { chain = -1; return v; })
	.fail([&](std::exception_ptr e) {
		try { std::rethrow_exception(e); }
		catch (const std::runtime_error& ex) { failed = ex.what(); }
		return 7;
	})
	.then([&](int v) { recovered = v; })
	.then([&]() {
		return q::all(
			q::with(tp_queue, 3).then([&](int v) { ++pool_runs; return v * 10; }),
			q::with(tp_queue, std::string("ab")).then([&](std::string s) { ++pool_runs; return s + "c"; }))
		.then([&](int a, std::string b) { all_sum = a + static_cast<int>(b.size()); });
	})
	.then([&]() {
		std::vector<q::promise<int>> ps;
		for (int i = 1; i <= 4; ++i)
			ps.push_back(q::with(tp_queue, i).then([&](int v) { ++pool_runs; return v * v; }));
		return q::all(std::move(ps), queue).then([&](std::vector<int>&& r) {
			for (int x : r) vec_count += static_cast<std::size_t>(x);
		});
	})
	.finally([&]() {
		tp->terminate(q::termination::linger).finally([&]() {
			tp->await_termination();
			bd->terminate(q::termination::linger);
		}, queue);
	});

	bd->start();
	bd->await_termination();

	CHECK(chain == 21);
	CHECK(failed == "boom");
	CHECK(recovered == 7);
	CHECK(all_sum == 33);
	CHECK(vec_count == 30);
	CHECK(pool_runs.load() == 6);
	std::puts("ok");
	return 0;
}
