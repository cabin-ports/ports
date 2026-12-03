#include <lo/lo_cpp.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#define CHECK(c)                                                              \
  do {                                                                        \
    if (!(c)) {                                                               \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__,   \
                   #c);                                                       \
      return 1;                                                               \
    }                                                                         \
  } while (0)

int main() {
  // It opens no socket.
  CHECK(lo::version() == "0.36");

  lo::Message m;
  CHECK(m.add_int32(42) == 0);
  CHECK(m.add_string("hi") == 0);
  CHECK(m.types() == "is" && m.argc() == 2);
  CHECK(m.length("/test") == 20);

  size_t size = 0;
  void *data = m.serialise("/test", nullptr, &size);
  CHECK(data != nullptr && size == 20);
  CHECK(std::strcmp(static_cast<const char *>(data), "/test") == 0);
  CHECK(std::memcmp(static_cast<char *>(data) + 8, ",is", 4) == 0);

  lo::Message::maybe r = lo::Message::deserialise(data, size);
  CHECK(r.first == 0 && r.second.types() == "is");
  CHECK(r.second.argv()[0]->i == 42);
  CHECK(std::strcmp(&r.second.argv()[1]->s, "hi") == 0);
  std::free(data);

  lo::Message v("id", 7, 2.5);
  CHECK(v.types() == "id" && v.argv()[1]->d == 2.5);

  const unsigned char bytes[3] = {1, 2, 3};
  lo::Blob blob(3, bytes);
  CHECK(blob.datasize() == 3 && blob.size() == 8);
  CHECK(std::memcmp(blob.dataptr(), bytes, 3) == 0);

  lo_timetag tt = {0x1234, 0x5678};
  lo::Bundle b(tt);
  b.add("/a", m);
  b.add("/b", v);
  CHECK(b.count() == 2);
  CHECK(b.length() == 16 + 4 + 16 + 4 + 20);
  CHECK(b.timestamp().sec == 0x1234 && b.timestamp().frac == 0x5678);
  std::string path;
  lo::Message got = b.get_message(1, path);
  CHECK(path == "/b" && got.types() == "id");

  lo::Address a("localhost", "7770");
  CHECK(a.is_valid() && a.ttl() == -1);
  CHECK(lo_address_get_protocol(a) == LO_UDP);
  CHECK(std::strcmp(lo_address_get_port(a), "7770") == 0);

  std::puts("ok");
  return 0;
}
