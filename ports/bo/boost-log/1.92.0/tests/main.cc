// Exercises Boost.Log's compiled core, global logger, attributes and
// stream sink (boost_log), and its filter and formatter parsers
// (boost_log_setup): trivial-logger records pass a parsed severity
// filter into a sink that formats them with a parsed format string.
// An IPC object name and an interprocess queue exercise the platform's
// compiled IPC sources, and a dump long enough for the SIMD routines
// checks whichever one the CPU selects against the generic format.
#include <boost/log/attributes/constant.hpp>
#include <boost/log/core/core.hpp>
#include <boost/log/sinks/sync_frontend.hpp>
#include <boost/log/sinks/text_ostream_backend.hpp>
#include <boost/log/trivial.hpp>
#include <boost/log/utility/ipc/object_name.hpp>
#include <boost/log/utility/ipc/reliable_message_queue.hpp>
#include <boost/log/utility/manipulators/dump.hpp>
#include <boost/log/utility/setup/filter_parser.hpp>
#include <boost/log/utility/setup/formatter_parser.hpp>
#include <boost/smart_ptr/make_shared_object.hpp>
#include <sstream>
#include <string>
#if defined(__linux__)
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace logging = boost::log;
typedef logging::sinks::synchronous_sink<logging::sinks::text_ostream_backend> Sink;
typedef logging::ipc::reliable_message_queue Queue;

#if defined(__linux__) && defined(__GLIBC__)
// A receive container whose insert, which the queue calls with its lock
// held, ends the process without releasing the lock.
struct ExitOnInsert {
    typedef char value_type;
    char* end() { return 0; }
    void insert(char*, const char*, const char*) { _exit(0); }
};
#endif

int main() {
    const boost::shared_ptr<std::ostringstream> out = boost::make_shared<std::ostringstream>();
    const boost::shared_ptr<logging::sinks::text_ostream_backend> backend =
        boost::make_shared<logging::sinks::text_ostream_backend>();
    backend->add_stream(out);
    const boost::shared_ptr<Sink> sink = boost::make_shared<Sink>(backend);
    sink->set_filter(logging::parse_filter("%Severity% >= warning"));
    sink->set_formatter(logging::parse_formatter("%Severity%|%Tag%|%Message%"));

    const boost::shared_ptr<logging::core> core = logging::core::get();
    core->add_sink(sink);
    core->add_global_attribute("Tag", logging::attributes::constant<std::string>("cabin"));

    BOOST_LOG_TRIVIAL(info) << "dropped";
    BOOST_LOG_TRIVIAL(warning) << "kept " << 1;
    core->set_filter(logging::parse_filter("%Tag% != cabin"));
    BOOST_LOG_TRIVIAL(fatal) << "dropped by the core";
    core->reset_filter();
    BOOST_LOG_TRIVIAL(error) << "kept " << 2;
    sink->flush();
    core->remove_all_sinks();

    const std::string name =
        logging::ipc::object_name(logging::ipc::object_name::global, "cabin").c_str();
    const std::string suffix = "boost.log.global.cabin";
    if (name.size() < suffix.size() ||
        name.compare(name.size() - suffix.size(), suffix.size(), suffix) != 0) {
        return 1;
    }

    const logging::ipc::object_name queue_name(logging::ipc::object_name::session, "cabin");
    Queue::remove(queue_name);
    Queue sender(logging::open_mode::open_or_create, queue_name, 4u, 64u, Queue::fail_on_overflow);
    Queue receiver(logging::open_mode::open_only, queue_name);
    std::string received;
    if (sender.send("hello", 5) != Queue::succeeded || !receiver.try_receive(received) ||
        received != "hello" || receiver.try_receive(received)) {
        return 1;
    }
#if defined(__linux__) && defined(__GLIBC__)
    // On glibc the queue's lock is a robust mutex: once a process dies
    // holding it, the next operation empties the queue and goes on,
    // instead of blocking until the alarm ends the test.
    if (sender.send("lost", 4) != Queue::succeeded) return 1;
    const pid_t child = fork();
    if (child == 0) {
        ExitOnInsert dying;
        receiver.receive(dying);
        _exit(1);
    }
    int status = 0;
    if (child < 0 || waitpid(child, &status, 0) != child || !WIFEXITED(status) ||
        WEXITSTATUS(status) != 0) {
        return 1;
    }
    alarm(10);
    received.clear();
    if (receiver.try_receive(received)) return 1;
    alarm(0);
    if (sender.send("after", 5) != Queue::succeeded || !receiver.try_receive(received) ||
        received != "after") {
        return 1;
    }
#endif

    // Two AVX2 strides of 1024 bytes, then 16-byte and shorter tails.
    unsigned char bytes[2100];
    std::string expected;
    for (std::size_t i = 0; i < sizeof(bytes); ++i) {
        bytes[i] = static_cast<unsigned char>(i * 7);
        if (i != 0) expected += ' ';
        expected += "0123456789abcdef"[bytes[i] >> 4];
        expected += "0123456789abcdef"[bytes[i] & 15];
    }
    std::ostringstream dumped;
    dumped << logging::dump(bytes, sizeof(bytes));
    if (dumped.str() != expected) return 1;

    return out->str() == "warning|cabin|kept 1\nerror|cabin|kept 2\n" ? 0 : 1;
}
