#include <msgpack.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void check(bool ok, const char* what, int line) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(cond) check((cond), #cond, __LINE__)

// {"key"=>[1, -2, true, nil], "blob"=><40 bytes>} as MessagePack.
std::string expected_message(const std::string& blob) {
  static const unsigned char head[] = {
      0x82, 0xa3, 'k', 'e', 'y', 0x94, 0x01, 0xfe, 0xc3, 0xc0,
      0xa4, 'b', 'l', 'o', 'b', 0xd9, 40,
  };
  return std::string(reinterpret_cast<const char*>(head), sizeof head) + blob;
}

void pack_message(msgpack_packer* pk, const std::string& blob) {
  CHECK(msgpack_pack_map(pk, 2) == 0);
  CHECK(msgpack_pack_str_with_body(pk, "key", 3) == 0);
  CHECK(msgpack_pack_array(pk, 4) == 0);
  CHECK(msgpack_pack_int(pk, 1) == 0);
  CHECK(msgpack_pack_int(pk, -2) == 0);
  CHECK(msgpack_pack_true(pk) == 0);
  CHECK(msgpack_pack_nil(pk) == 0);
  CHECK(msgpack_pack_str_with_body(pk, "blob", 4) == 0);
  CHECK(msgpack_pack_str_with_body(pk, blob.data(), blob.size()) == 0);
}

}  // namespace

int main() {
  const std::string blob(40, 'x');
  const std::string message = expected_message(blob);

  // The vrefbuffer references a body longer than its ref_size (32) in
  // place instead of copying it.
  msgpack_vrefbuffer vbuf;
  CHECK(msgpack_vrefbuffer_init(&vbuf, 0, 0));
  msgpack_packer pk;
  msgpack_packer_init(&pk, &vbuf, msgpack_vrefbuffer_write);
  pack_message(&pk, blob);
  const msgpack_iovec* vec = msgpack_vrefbuffer_vec(&vbuf);
  const size_t veclen = msgpack_vrefbuffer_veclen(&vbuf);
  std::string gathered;
  bool referenced = false;
  for (size_t i = 0; i < veclen; ++i) {
    const char* base = static_cast<const char*>(vec[i].iov_base);
    gathered.append(base, vec[i].iov_len);
    referenced = referenced || base == blob.data();
  }
  CHECK(gathered == message);
  CHECK(referenced);
  msgpack_vrefbuffer_destroy(&vbuf);

  // Two messages fed to the streaming unpacker three bytes at a time.
  const std::string stream = message + message;
  msgpack_unpacker unp;
  CHECK(msgpack_unpacker_init(&unp, 8));
  msgpack_unpacked result;
  msgpack_unpacked_init(&result);
  int decoded = 0;
  for (size_t pos = 0; pos < stream.size(); pos += 3) {
    const size_t n = stream.size() - pos < 3 ? stream.size() - pos : 3;
    CHECK(msgpack_unpacker_reserve_buffer(&unp, n));
    std::memcpy(msgpack_unpacker_buffer(&unp), stream.data() + pos, n);
    msgpack_unpacker_buffer_consumed(&unp, n);
    msgpack_unpack_return ret;
    while ((ret = msgpack_unpacker_next(&unp, &result)) ==
           MSGPACK_UNPACK_SUCCESS) {
      ++decoded;
      char text[128];
      const int len =
          msgpack_object_print_buffer(text, sizeof text, result.data);
      const std::string expected_text =
          "{\"key\"=>[1, -2, true, nil], \"blob\"=>\"" + blob + "\"}";
      CHECK(len == static_cast<int>(expected_text.size()));
      CHECK(expected_text == text);

      // msgpack_pack_object re-encodes the decoded object byte for byte.
      msgpack_sbuffer sbuf;
      msgpack_sbuffer_init(&sbuf);
      msgpack_packer repk;
      msgpack_packer_init(&repk, &sbuf, msgpack_sbuffer_write);
      CHECK(msgpack_pack_object(&repk, result.data) == 0);
      CHECK(std::string(sbuf.data, sbuf.size) == message);

      msgpack_unpacked again;
      msgpack_unpacked_init(&again);
      size_t off = 0;
      CHECK(msgpack_unpack_next(&again, sbuf.data, sbuf.size, &off) ==
            MSGPACK_UNPACK_SUCCESS);
      CHECK(msgpack_object_equal(again.data, result.data));
      msgpack_unpacked_destroy(&again);
      msgpack_sbuffer_destroy(&sbuf);
    }
    CHECK(ret == MSGPACK_UNPACK_CONTINUE);
  }
  CHECK(decoded == 2);
  msgpack_unpacked_destroy(&result);
  msgpack_unpacker_destroy(&unp);

  // Zone allocations are freed together with the zone.
  msgpack_zone* zone = msgpack_zone_new(MSGPACK_ZONE_CHUNK_SIZE);
  CHECK(zone != 0);
  if (zone != 0) {
    void* p = msgpack_zone_malloc(zone, 100);
    CHECK(p != 0);
    CHECK(!msgpack_zone_is_empty(zone));
    msgpack_zone_free(zone);
  }

  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("msgpack-c C++ consumer: ok");
  return 0;
}
