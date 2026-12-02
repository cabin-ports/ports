// No socket is opened, because the sandbox and the CI probe allow none.
#include <kissnet.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

namespace kn = kissnet;

static int failures = 0;

static void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
  }
}

static std::string parse_error(const char* s) {
  try {
    kn::endpoint e(s);
  } catch (const std::runtime_error& ex) {
    return ex.what();
  }
  return "";
}

static void endpoints() {
  kn::endpoint e("127.0.0.1:8080");
  check(e.address == "127.0.0.1" && e.port == 8080, "address:port");

  // The last ':' splits, so a bracketed IPv6 address keeps its colons.
  kn::endpoint v6("[::1]:443");
  check(v6.address == "[::1]" && v6.port == 443, "bracketed IPv6");

  kn::endpoint lo("h:0"), hi("h:65535");
  check(lo.port == 0 && hi.port == 65535, "port bounds");

  kn::endpoint pair("example.org", 53);
  check(pair.address == "example.org" && pair.port == 53, "(address, port)");

  kn::endpoint none;
  check(none.address.empty() && none.port == 0, "default endpoint");

  check(!kn::endpoint::is_valid_port_number(65536), "65536 invalid");
  check(kn::endpoint::is_valid_port_number(0), "0 valid");
  check(kn::endpoint::is_valid_port_number(1), "1 valid");
  check(kn::endpoint::is_valid_port_number(65535), "65535 valid");

  check(parse_error("nocolon") == "string is not of address:port form", "no colon");
  check(parse_error("host:") == "string has ':' as last character. Expected port number here",
        "trailing colon");
  check(parse_error("host:65536") == "Invalid port number 65536", "port 65536");
}

static void buffers() {
  kn::buffer<4> b{};
  check(b.size() == 4, "buffer size");
  check(b[0] == std::byte{0} && b[3] == std::byte{0}, "buffer zero-initialised");
  b[0] = std::byte{0xde};
  b[3] = std::byte{0xad};
  check(b[0] == std::byte{0xde} && b[1] == std::byte{0} && b[3] == std::byte{0xad},
        "buffer holds written bytes");
}

static void statuses() {
  using S = kn::socket_status;
  check(S::errored == 0 && S::valid == 1 && S::cleanly_disconnected == 2 &&
            S::non_blocking_would_have_blocked == 3 && S::timed_out == 4,
        "status values");

  check(!S() && S() == S::errored, "default status is errored");
  check(S(true) == S::valid && S(false) == S::errored, "status from bool");

  check(!S(S::errored), "errored is false");
  check(S(S::valid), "valid is true");
  check(S(S::cleanly_disconnected), "cleanly_disconnected is true");
  check(S(S::non_blocking_would_have_blocked), "would_have_blocked is true");
  check(S(S::timed_out), "timed_out is true");

  check(S(S::timed_out).get_value() == 4 && S(S::valid).get_value() == 1, "get_value");
  check(!(S(S::valid) == S::errored), "operator== differs");
}

static void invalid_socket() {
  kn::tcp_socket t;
  kn::udp_socket u;
  check(!t.is_valid() && !static_cast<bool>(t), "default tcp socket is invalid");
  check(!u.is_valid(), "default udp socket is invalid");
  check(t.get_bind_loc().address.empty() && t.get_bind_loc().port == 0, "no bind location");
  check(kn::tcp_socket::get_protocol() == kn::protocol::tcp, "tcp protocol");
  check(kn::udp_socket::get_protocol() == kn::protocol::udp, "udp protocol");
}

static std::string reported;

static void errors() {
  kn::error::callback = [](const std::string& s, void*) { reported = s; };
  kn::error::abortOnFatalError = false;
  kn::error::handle("boom");
  check(reported == "boom", "error callback");
}

int main() {
  endpoints();
  buffers();
  statuses();
  invalid_socket();
  errors();
  if (failures != 0) return 1;
  std::puts("ok");
  return 0;
}
