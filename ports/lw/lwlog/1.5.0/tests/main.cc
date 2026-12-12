#include <cstdio>
#include <string>
#include <string_view>

#include "lwlog.h"

namespace
{
	std::string out;

	template<typename BufferLimits, typename FlushPolicy, typename ThreadingPolicy>
	struct capture_sink : lwlog::sinks::sink<false, BufferLimits, ThreadingPolicy>
	{
		using base = lwlog::sinks::sink<false, BufferLimits, ThreadingPolicy>;

		void sink_it(const lwlog::details::record<BufferLimits>& record) override
		{
			out += base::m_pattern.compile(record);
			base::m_pattern.reset_pattern();
		}

		void sink_it(std::string_view message) override
		{
			out += message;
		}
	};

	using sync_logger = lwlog::logger<lwlog::default_memory_buffer_limits,
		lwlog::synchronous_policy, lwlog::immediate_flush_policy,
		lwlog::single_threaded_policy, capture_sink>;

	using async_logger = lwlog::logger<lwlog::default_memory_buffer_limits,
		lwlog::asynchronous_policy<>, lwlog::immediate_flush_policy,
		lwlog::multi_threaded_policy, capture_sink>;

	int failures = 0;

	void check(const char* what, const std::string& got, const std::string& want)
	{
		if (got != want)
		{
			std::fprintf(stderr, "%s: got \"%s\", want \"%s\"\n", what, got.c_str(), want.c_str());
			++failures;
		}
	}
}

int main()
{
	check("level name", lwlog::level_details::to_string(lwlog::level::critical), "critical");

	{
		sync_logger log("T");
		log.set_pattern("[%l] %n: %v");
		log.info("x={} y={}", 5, "foo");
		check("formatted", out, "[info] T: x=5 y=foo\n");
		out.clear();

		log.set_level_filter(lwlog::level::error);
		log.info("dropped");
		check("filtered", out, "");
		log.error("e{}", 1);
		check("passed", out, "[error] T: e1\n");
		out.clear();
	}

	{
		async_logger log("A");
		log.set_pattern("[%l] %v");
		log.warning("n={}", 42);
	}
	check("async", out, "[warning] n=42\n");
	return failures;
}
