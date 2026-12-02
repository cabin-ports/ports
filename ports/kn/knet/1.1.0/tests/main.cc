// Offline checks: the sandbox and CI probe allow no sockets, so no call below opens one.
#include <knet/kaddress.h>
#include <knet/knetfwd.h>
#include <knet/kuserdata.h>
#include <knet/kutils.h>

#include <cstdio>
#include <string>

static int failures = 0;
#define CHECK(cond)                                                        \
  do {                                                                     \
    if (!(cond)) {                                                         \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                          \
    }                                                                      \
  } while (0)

using namespace knet;

static void addresses() {
  address v4;
  CHECK(v4.pton(family_t::Ipv4, "192.168.0.1", 8888));
  CHECK(v4.get_family() == family_t::Ipv4);
  std::string ip;
  uint16_t port = 0;
  CHECK(v4.ntop(ip, port));
  CHECK(ip == "192.168.0.1" && port == 8888);
  CHECK(v4.to_string() == "192.168.0.1:8888");

  address v6;
  CHECK(v6.pton(family_t::Ipv6, "fe80::d8bd:224e:a969:1f0d", 443));
  CHECK(v6.get_family() == family_t::Ipv6);
  CHECK(v6.ntop(ip, port));
  CHECK(ip == "fe80::d8bd:224e:a969:1f0d" && port == 443);
  CHECK(v6.to_string() == "fe80::d8bd:224e:a969:1f0d:443");

  address bad;
  CHECK(!bad.pton(family_t::Ipv4, "not an address", 1));
  CHECK(std::to_string(family_t::Ipv4) == "Ipv4");
  CHECK(std::to_string(family_t::Ipv6) == "Ipv6");
  CHECK(std::to_string(family_t::Unknown) == "Unknown");

  CHECK(v4.get_rawfamily() == address::get_rawfamily_by_family(family_t::Ipv4));
  CHECK(v6.get_rawfamily() == address::get_rawfamily_by_family(family_t::Ipv6));
  CHECK(address::get_family_by_rawfamily(v6.get_rawfamily()) == family_t::Ipv6);
  CHECK(v4.get_rawfamily() != v6.get_rawfamily());
  CHECK(v4.get_socklen() > 0 && v4.get_socklen() < v6.get_socklen());
}

static void userdatas() {
  CHECK(userdata().type == userdata::unknown);
  CHECK(userdata().as_ptr<int>() == nullptr);

  int x = 7;
  userdata p(&x);
  CHECK(p.type == userdata::pointer && p.as_ptr<int>() == &x);

  userdata i(-42);
  CHECK(i.type == userdata::integral && i.data.i64 == -42);
  CHECK(i.as_ptr<int>() == nullptr);

  userdata f(2.5);
  CHECK(f.type == userdata::floatpoint && f.data.f64 == 2.5);
}

static void utils() {
  CHECK(tm2str(ms2tm(0, false)) == "1970/01/01 00:00:00");
  CHECK(tm2str(ms2tm(1700000000999, false)) == "2023/11/14 22:13:20");
  CHECK(tm2str(ms2tm(1700000000000, false), "%H-%M") == "22-13");

  CHECK(u32rand_between(5, 5) == 5);
  CHECK(s32rand_between(-3, -3) == -3);
  for (int n = 0; n < 100; ++n) {
    const uint32_t u = u32rand_between(10, 12);
    CHECK(u >= 10 && u <= 12);
    const int32_t s = s32rand_between(-2, 2);
    CHECK(s >= -2 && s <= 2);
    const float f = f32rand();
    CHECK(f >= 0.0f && f <= 1.0f);
  }

  const int64_t before = now_ms();
  sleep_ms(100);
  CHECK(now_ms() - before >= 50);

  CHECK(KNET_VERSION_MAJOR == 1 && KNET_VERSION_MINOR == 1 &&
        KNET_VERSION_PATCH == 0);

  char data[4] = {};
  buffer b(data, sizeof(data));
  CHECK(b.data == data && b.size == 4);
  CHECK(buffer().data == nullptr && buffer().size == 0);
}

int main() {
  addresses();
  userdatas();
  utils();
  return failures == 0 ? 0 : 1;
}
