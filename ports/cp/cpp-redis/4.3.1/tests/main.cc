// Offline: a scripted tcp_client_iface stands in for the server, so the real client,
// redis_connection and reply builders run without a socket.
#include <cpp_redis/cpp_redis>

#include <chrono>
#include <cstdio>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#endif

namespace {

int failures = 0;

void check(bool ok, int line, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(expr) check((expr), __LINE__, #expr)

// Answers each RESP command written to it: SET -> +OK, GET -> bulk "hello",
// INCR -> :42, anything else -> -ERR.  Replies go back from another thread, split
// in two reads, as a real socket would deliver them.
class fake_tcp_client : public cpp_redis::network::tcp_client_iface {
public:
  ~fake_tcp_client() override { join(); }

  void join() {
    for (auto& t : m_threads) t.join();
    m_threads.clear();
  }

  void connect(const std::string&, std::uint32_t, std::uint32_t) override { m_connected = true; }
  void disconnect(bool) override { m_connected = false; }
  bool is_connected() const override { return m_connected; }
  void set_on_disconnection_handler(const disconnection_handler_t&) override {}

  void async_read(read_request& request) override { m_on_read = request.async_read_callback; }

  void async_write(write_request& request) override {
    std::string in(request.buffer.begin(), request.buffer.end());
    m_written += in;
    std::string out;
    for (const auto& cmd : parse(in)) {
      if (cmd[0] == "SET") out += "+OK\r\n";
      else if (cmd[0] == "GET") out += "$5\r\nhello\r\n";
      else if (cmd[0] == "INCR") out += ":42\r\n";
      else out += "-ERR unknown command\r\n";
    }
    m_threads.emplace_back([this, out] {
      std::size_t half = out.size() / 2;
      for (const std::string& part : {out.substr(0, half), out.substr(half)}) {
        read_result result = {true, std::vector<char>(part.begin(), part.end())};
        auto on_read = m_on_read;  // the handler re-arms async_read, replacing m_on_read
        on_read(result);
      }
    });
    if (request.async_write_callback) {
      write_result result = {true, request.buffer.size()};
      request.async_write_callback(result);
    }
  }

  std::string m_written;

private:
  static std::vector<std::vector<std::string>> parse(const std::string& s) {
    std::vector<std::vector<std::string>> cmds;
    std::size_t pos = 0;
    while (pos < s.size()) {
      std::size_t n = std::stoul(s.substr(pos + 1));
      pos = s.find("\r\n", pos) + 2;
      std::vector<std::string> args;
      for (std::size_t i = 0; i < n; ++i) {
        std::size_t len = std::stoul(s.substr(pos + 1));
        pos = s.find("\r\n", pos) + 2;
        args.push_back(s.substr(pos, len));
        pos += len + 2;
      }
      cmds.push_back(args);
    }
    return cmds;
  }

  bool m_connected = false;
  async_read_callback_t m_on_read;
  std::vector<std::thread> m_threads;
};

}  // namespace

int main() {
#ifdef _WIN32
  // tacopie's io_service, built by the default client, opens a socket for its
  // self-pipe: without WSAStartup that throws and the process aborts.  Never
  // cleaned up: the leaked client below keeps the io_service running.
  WSADATA data;
  CHECK(WSAStartup(MAKEWORD(2, 2), &data) == 0);
#endif

  std::fprintf(stderr, "block 1\n");
  // reply_builder: one stream, every RESP type, popped in order.
  {
    cpp_redis::builders::reply_builder builder;
    builder << "+OK\r\n:-7\r\n$5\r\nhe\r\nl\r\n*2\r\n:1\r\n$2\r\nhi\r\n-ERR bad\r\n$-1\r\n";
    CHECK(builder.reply_available());

    const cpp_redis::reply& simple = builder.get_front();
    CHECK(simple.is_simple_string() && simple.as_string() == "OK");
    builder.pop_front();

    CHECK(builder.get_front().is_integer() && builder.get_front().as_integer() == -7);
    builder.pop_front();

    CHECK(builder.get_front().is_bulk_string() && builder.get_front().as_string() == "he\r\nl");
    builder.pop_front();

    const cpp_redis::reply& array = builder.get_front();
    CHECK(array.is_array() && array.as_array().size() == 2);
    CHECK(array.as_array()[0].as_integer() == 1 && array.as_array()[1].as_string() == "hi");
    builder.pop_front();

    CHECK(builder.get_front().is_error() && builder.get_front().error() == "ERR bad");
    builder.pop_front();

    CHECK(builder.get_front().is_null());
    builder.pop_front();
    CHECK(!builder.reply_available());

    // A reply split across writes completes only once its last byte arrives.
    builder << "$3\r\nab";
    CHECK(!builder.reply_available());
    builder << "c\r\n";
    CHECK(builder.reply_available() && builder.get_front().as_string() == "abc");

    // Malformed input is rejected.
    cpp_redis::builders::reply_builder bad;
    bool threw = false;
    try {
      bad << "?oops\r\n";
    } catch (const cpp_redis::redis_error&) {
      threw = true;
    }
    CHECK(threw);
  }

  std::fprintf(stderr, "block 2\n");
  // client over the scripted connection: pipelined commands get their replies in order.
  {
    auto tcp = std::make_shared<fake_tcp_client>();
    cpp_redis::client client(tcp);
    CHECK(!client.is_connected());
    client.connect("127.0.0.1", 6379);
    CHECK(client.is_connected());

    std::mutex m;
    std::vector<cpp_redis::reply> replies;
    auto keep = [&](cpp_redis::reply& r) {
      std::lock_guard<std::mutex> lock(m);
      replies.push_back(r);
    };
    client.set("key", "value", keep);
    client.get("key", keep);
    client.incr("counter", keep);
    client.send({"NOPE"}, keep);
    client.sync_commit();
    tcp->join();  // the reader thread is still inside the client until it returns

    CHECK(tcp->m_written.rfind("*3\r\n$3\r\nSET\r\n$3\r\nkey\r\n$5\r\nvalue\r\n", 0) == 0);
    std::lock_guard<std::mutex> lock(m);
    CHECK(replies.size() == 4);
    if (replies.size() == 4) {
      CHECK(replies[0].is_simple_string() && replies[0].as_string() == "OK");
      CHECK(replies[1].is_bulk_string() && replies[1].as_string() == "hello");
      CHECK(replies[2].is_integer() && replies[2].as_integer() == 42);
      CHECK(replies[3].is_error() && replies[3].error() == "ERR unknown command");
    }

    client.disconnect(true);
    CHECK(!client.is_connected());
  }

  std::fprintf(stderr, "block 3\n");
  // The default client (tacopie) starts disconnected, refuses to write, and fails
  // the queued command's callback.  Leaked on purpose: clear_callbacks() leaves a
  // detached thread that still touches the client after the callback ran.
  {
    auto* client = new cpp_redis::client;
    CHECK(!client->is_connected());
    auto failure = std::make_shared<std::promise<std::string>>();
    client->ping([failure](cpp_redis::reply& r) { failure->set_value(r.is_error() ? r.error() : ""); });
    bool threw = false;
    try {
      client->commit();
    } catch (const cpp_redis::redis_error&) {
      threw = true;
    }
    CHECK(threw);
    std::future<std::string> got = failure->get_future();
    CHECK(got.wait_for(std::chrono::seconds(10)) == std::future_status::ready);
    if (got.wait_for(std::chrono::seconds(0)) == std::future_status::ready) CHECK(got.get() == "network failure");
  }

  return failures == 0 ? 0 : 1;
}
