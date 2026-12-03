#include <intel-pt.h>

#include <cstddef>
#include <cstdio>
#include <cstring>

static int failures;

#define CHECK(cond)                                                         \
  do {                                                                      \
    if (!(cond)) {                                                          \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                \
      failures++;                                                           \
    }                                                                       \
  } while (0)

/* Packets from the Intel SDM, written out byte by byte. */
static const uint8_t stream[] = {
    /* PSB */ 0x02, 0x82, 0x02, 0x82, 0x02, 0x82, 0x02, 0x82,
    0x02, 0x82, 0x02, 0x82, 0x02, 0x82, 0x02, 0x82,
    /* PAD */ 0x00,
    /* TSC */ 0x19, 0x08, 0x07, 0x06, 0x05, 0x04, 0x03, 0x02,
    /* CBR */ 0x02, 0x03, 0x14, 0x00,
    /* TNT-8, taken/not-taken bits 100101 */ 0xca,
    /* PSBEND */ 0x02, 0x23,
    /* TSC cut short */ 0x19, 0x08,
};

static const uint8_t bad_opcode[] = {
    0x02, 0x82, 0x02, 0x82, 0x02, 0x82, 0x02, 0x82,
    0x02, 0x82, 0x02, 0x82, 0x02, 0x82, 0x02, 0x82,
    0x02, 0xff,
};

static struct pt_packet_decoder *open_decoder(struct pt_config *config,
                                              const uint8_t *buf, size_t len) {
  pt_config_init(config);
  config->begin = const_cast<uint8_t *>(buf);
  config->end = const_cast<uint8_t *>(buf) + len;
  return pt_pkt_alloc_decoder(config);
}

int main(void) {
  struct pt_version v = pt_library_version();
  CHECK(v.major == 2 && v.minor == 2 && v.patch == 1);
  CHECK(LIBIPT_VERSION == 0x202);

  struct pt_config config;
  struct pt_packet_decoder *dec = open_decoder(&config, stream, sizeof(stream));
  struct pt_packet pkt;
  CHECK(dec != NULL);
  if (dec == NULL)
    return 1;
  CHECK(pt_pkt_sync_forward(dec) >= 0);

  CHECK(pt_pkt_next(dec, &pkt, sizeof(pkt)) == 16);
  CHECK(pkt.type == ppt_psb && pkt.size == 16);

  CHECK(pt_pkt_next(dec, &pkt, sizeof(pkt)) == 1);
  CHECK(pkt.type == ppt_pad);

  CHECK(pt_pkt_next(dec, &pkt, sizeof(pkt)) == 8);
  CHECK(pkt.type == ppt_tsc && pkt.payload.tsc.tsc == 0x02030405060708ull);

  CHECK(pt_pkt_next(dec, &pkt, sizeof(pkt)) == 4);
  CHECK(pkt.type == ppt_cbr && pkt.payload.cbr.ratio == 0x14);

  CHECK(pt_pkt_next(dec, &pkt, sizeof(pkt)) == 1);
  CHECK(pkt.type == ppt_tnt_8 && pkt.payload.tnt.bit_size == 6 &&
        pkt.payload.tnt.payload == 0x25);

  CHECK(pt_pkt_next(dec, &pkt, sizeof(pkt)) == 2);
  CHECK(pkt.type == ppt_psbend);

  uint64_t off = 0;
  CHECK(pt_pkt_get_offset(dec, &off) == 0 && off == 32);
  {
    int rc = pt_pkt_next(dec, &pkt, sizeof(pkt));
    CHECK(rc == -pte_eos);
    CHECK(pt_errcode(rc) == pte_eos);
    CHECK(std::strcmp(pt_errstr(pt_errcode(rc)), pt_errstr(pte_eos)) == 0);
  }
  pt_pkt_free_decoder(dec);

  dec = open_decoder(&config, bad_opcode, sizeof(bad_opcode));
  CHECK(dec != NULL);
  if (dec != NULL) {
    CHECK(pt_pkt_sync_forward(dec) >= 0);
    CHECK(pt_pkt_next(dec, &pkt, sizeof(pkt)) == 16);
    CHECK(pt_pkt_next(dec, &pkt, sizeof(pkt)) == -pte_bad_opc);
    pt_pkt_free_decoder(dec);
  }

  /* The encoder must write back what the decoder read. */
  uint8_t out[16];
  std::memset(out, 0, sizeof(out));
  pt_config_init(&config);
  config.begin = out;
  config.end = out + sizeof(out);
  struct pt_encoder *enc = pt_alloc_encoder(&config);
  CHECK(enc != NULL);
  if (enc != NULL) {
    std::memset(&pkt, 0, sizeof(pkt));
    pkt.type = ppt_tsc;
    pkt.payload.tsc.tsc = 0x02030405060708ull;
    CHECK(pt_enc_next(enc, &pkt) == 8);
    CHECK(std::memcmp(out, stream + 17, 8) == 0);
    std::memset(&pkt, 0, sizeof(pkt));
    pkt.type = ppt_cbr;
    pkt.payload.cbr.ratio = 0x14;
    CHECK(pt_enc_next(enc, &pkt) == 4);
    CHECK(std::memcmp(out + 8, stream + 25, 4) == 0);
    pt_free_encoder(enc);
  }

  if (failures == 0)
    std::puts("libipt consumer test passed");
  return failures != 0;
}
