// C++ consumer: decode, format and encode through the public API.
#include <Zydis/Zydis.h>

#include <cstdio>
#include <cstring>

static int failures = 0;

static void check(int ok, const char* what, int line) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}
#define CHECK(cond) check((cond), #cond, __LINE__)

int main() {
  CHECK(ZydisGetVersion() == ZYDIS_VERSION);
  CHECK(ZydisIsFeatureEnabled(ZYDIS_FEATURE_ENCODER) == ZYAN_STATUS_TRUE);

  /* The README's sample, disassembled one instruction at a time. */
  static const ZyanU8 data[] = {0x51, 0x8D, 0x45, 0xFF, 0x50, 0xFF, 0x75, 0x0C, 0xFF,
                                0x75, 0x08, 0xFF, 0x15, 0xA0, 0xA5, 0x48, 0x76, 0x85,
                                0xC0, 0x0F, 0x88, 0xFC, 0xDA, 0x02, 0x00};
  static const unsigned lengths[] = {1, 3, 1, 3, 3, 6, 2, 6};
  static const char* const texts[] = {
      "push rcx",
      "lea eax, [rbp-0x01]",
      "push rax",
      "push [rbp+0x0C]",
      "push [rbp+0x08]",
      "call [0x008000007588A5B1]",
      "test eax, eax",
      "js 0x007FFFFFFF42DB15",
  };
  ZyanU64 address = 0x007FFFFFFF400000ULL;
  ZyanUSize offset = 0;
  unsigned count = 0;
  ZydisDisassembledInstruction insn;
  while (count < 8 && ZYAN_SUCCESS(ZydisDisassembleIntel(ZYDIS_MACHINE_MODE_LONG_64, address,
                                                        data + offset, sizeof(data) - offset,
                                                        &insn))) {
    CHECK(insn.info.length == lengths[count]);
    CHECK(std::strcmp(insn.text, texts[count]) == 0);
    offset += insn.info.length;
    address += insn.info.length;
    ++count;
  }
  CHECK(count == 8 && offset == sizeof(data));

  CHECK(ZYAN_SUCCESS(
      ZydisDisassembleIntel(ZYDIS_MACHINE_MODE_LONG_64, 0, data, sizeof(data), &insn)));
  CHECK(insn.info.mnemonic == ZYDIS_MNEMONIC_PUSH);
  CHECK(std::strcmp(ZydisMnemonicGetString(insn.info.mnemonic), "push") == 0);

  /* AT&T syntax of the same first instruction. */
  CHECK(ZYAN_SUCCESS(ZydisDisassembleATT(ZYDIS_MACHINE_MODE_LONG_64, 0, data, sizeof(data), &insn)));
  CHECK(std::strcmp(insn.text, "push %rcx") == 0);

  /* A truncated call instruction is reported, not guessed. */
  CHECK(ZydisDisassembleIntel(ZYDIS_MACHINE_MODE_LONG_64, 0, data + 11, 3, &insn) ==
        ZYDIS_STATUS_NO_MORE_DATA);

  /* The encoder: mov rax, 0x1337. */
  ZydisEncoderRequest req;
  std::memset(&req, 0, sizeof(req));
  req.mnemonic = ZYDIS_MNEMONIC_MOV;
  req.machine_mode = ZYDIS_MACHINE_MODE_LONG_64;
  req.operand_count = 2;
  req.operands[0].type = ZYDIS_OPERAND_TYPE_REGISTER;
  req.operands[0].reg.value = ZYDIS_REGISTER_RAX;
  req.operands[1].type = ZYDIS_OPERAND_TYPE_IMMEDIATE;
  req.operands[1].imm.u = 0x1337;
  ZyanU8 out[ZYDIS_MAX_INSTRUCTION_LENGTH];
  ZyanUSize out_length = sizeof(out);
  CHECK(ZYAN_SUCCESS(ZydisEncoderEncodeInstruction(&req, out, &out_length)));
  static const ZyanU8 expected[] = {0x48, 0xC7, 0xC0, 0x37, 0x13, 0x00, 0x00};
  CHECK(out_length == sizeof(expected) && std::memcmp(out, expected, sizeof(expected)) == 0);

  if (failures) return 1;
  std::puts("ok");
  return 0;
}
