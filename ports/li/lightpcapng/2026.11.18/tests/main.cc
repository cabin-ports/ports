
#include <light_pcapng_ext.h>

// light_io_mem.h has no extern "C" guard of its own.
extern "C" {
#include <light_io_mem.h>
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define CHECK(c)                                                            \
  do {                                                                      \
    if (!(c)) {                                                             \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      return 1;                                                             \
    }                                                                       \
  } while (0)

#define NPACKETS 3

static const uint32_t kLen[NPACKETS] = {60, 101, 7};

static void fill(uint8_t *buf, uint32_t len, int k) {
  for (uint32_t i = 0; i < len; i++) buf[i] = (uint8_t)(i * 7 + k);
}

static int write_capture(const char *path) {
  light_pcapng w = light_pcapng_open(path, "wb");
  CHECK(w != NULL);
  light_packet_interface iface;
  memset(&iface, 0, sizeof iface);
  iface.link_type = 1;
  iface.name = (char *)"eth0";
  iface.description = (char *)"lan";
  iface.timestamp_resolution = 1000000000;
  CHECK(light_write_interface_block(w, &iface) == 0);
  for (int k = 0; k < NPACKETS; k++) {
    uint8_t data[128];
    light_packet_header h;
    memset(&h, 0, sizeof h);
    fill(data, kLen[k], k);
    h.timestamp.tv_sec = 1627228100 + k;
    h.timestamp.tv_nsec = 5000 + k;
    h.captured_length = kLen[k];
    h.original_length = 1500;
    h.flags = 1;
    h.queue = (uint32_t)k + 1;
    h.dropcount = (uint64_t)k * 2;
    h.comment = k == 1 ? (char *)"second" : NULL;
    CHECK(light_write_packet(w, &iface, &h, data) == 0);
  }
  CHECK(light_pcapng_close(w) == 0);
  return 0;
}

static int check_packets(light_pcapng r) {
  for (int k = 0; k < NPACKETS; k++) {
    light_packet_interface iface;
    light_packet_header h;
    const uint8_t *data = NULL;
    uint8_t want[128];
    memset(&iface, 0, sizeof iface);
    memset(&h, 0, sizeof h);
    CHECK(light_read_packet(r, &iface, &h, &data) == 0);
    CHECK(data != NULL);
    CHECK(iface.link_type == 1);
    CHECK(strcmp(iface.name, "eth0") == 0);
    CHECK(strcmp(iface.description, "lan") == 0);
    CHECK(iface.timestamp_resolution == 1000000000);
    CHECK(h.timestamp.tv_sec == 1627228100 + k);
    CHECK(h.timestamp.tv_nsec == 5000 + k);
    CHECK(h.captured_length == kLen[k]);
    CHECK(h.original_length == 1500);
    CHECK(h.flags == 1);
    CHECK(h.queue == (uint32_t)k + 1);
    CHECK(h.dropcount == (uint64_t)k * 2);
    if (k == 1) {
      CHECK(h.comment != NULL && strcmp(h.comment, "second") == 0);
    } else {
      CHECK(h.comment == NULL);
    }
    free(h.comment);
    fill(want, kLen[k], k);
    CHECK(memcmp(data, want, kLen[k]) == 0);
  }
  light_packet_interface iface;
  light_packet_header h;
  const uint8_t *data = NULL;
  CHECK(light_read_packet(r, &iface, &h, &data) != 0);
  return 0;
}

static int read_capture(const char *path) {
  light_pcapng r = light_pcapng_open(path, "rb");
  CHECK(r != NULL);
  CHECK(light_pcang_get_file_info(r)->major_version == 1);
  if (check_packets(r)) return 1;
  CHECK(light_pcapng_close(r) == 0);
  return 0;
}

static int magic_is(const char *path, const unsigned char *magic, size_t n) {
  unsigned char head[4];
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  size_t got = fread(head, 1, sizeof head, f);
  fclose(f);
  return got == sizeof head && memcmp(head, magic, n) == 0;
}

static int roundtrip(const char *dir, const char *name,
                     const unsigned char *magic, size_t n) {
  char path[1024];
  snprintf(path, sizeof path, "%s/lightpcapng-cc-%s", dir, name);
  if (write_capture(path)) return 1;
  // The extension picks the codec, so the raw bytes show it was applied.
  CHECK(magic_is(path, magic, n));
  if (read_capture(path)) return 1;
  CHECK(remove(path) == 0);
  return 0;
}

int main(void) {
  static const unsigned char kPcapng[] = {0x0a, 0x0d, 0x0d, 0x0a};
  static const unsigned char kZstd[] = {0x28, 0xb5, 0x2f, 0xfd};
  static const unsigned char kGzip[] = {0x1f, 0x8b};
  // The working directory is not writable under the probe's sandbox.
  const char *dir = getenv("TMPDIR");
  if (!dir) dir = getenv("TMP");
  if (!dir) dir = getenv("TEMP");
  if (!dir) dir = "/tmp";

  if (roundtrip(dir, "plain.pcapng", kPcapng, sizeof kPcapng)) return 1;
  if (roundtrip(dir, "zstd.pcapng.zst", kZstd, sizeof kZstd)) return 1;
  if (roundtrip(dir, "gzip.pcapng.gz", kGzip, sizeof kGzip)) return 1;

  // Read the same capture back from memory.
  char path[1024];
  snprintf(path, sizeof path, "%s/lightpcapng-cc-mem.pcapng", dir);
  if (write_capture(path)) return 1;
  FILE *f = fopen(path, "rb");
  CHECK(f != NULL);
  static uint8_t bytes[4096];
  size_t size = fread(bytes, 1, sizeof bytes, f);
  fclose(f);
  CHECK(remove(path) == 0);
  CHECK(size > 0 && size < sizeof bytes);
  light_pcapng r = light_pcapng_create(light_io_mem_create(bytes, size), "rb", NULL);
  CHECK(r != NULL);
  if (check_packets(r)) return 1;
  CHECK(light_pcapng_close(r) == 0);
  return 0;
}
