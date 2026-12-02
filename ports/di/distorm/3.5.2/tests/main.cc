#include <distorm.h>
#include <mnemonics.h>

#include <cstdio>
#include <cstring>

#define STR(w) ((const char*)(w).p)

int main() {
  static const unsigned char code[] = {0x55, 0x8B, 0xEC, 0xC3};
  static const unsigned char code64[] = {0x48, 0x89, 0xE5};
  static const unsigned char trunc[] = {0xB8, 0x01, 0x00};
  _DecodedInst in[16];
  _DInst di[16];
  _CodeInfo ci;
  unsigned int n = 0;

  if (distorm_version() != 0x030502) return 1;

  if (distorm_decode(0, code, 4, Decode32Bits, in, 16, &n) != DECRES_SUCCESS || n != 3) return 2;
  if (std::strcmp(STR(in[0].mnemonic), "PUSH") != 0 || std::strcmp(STR(in[0].operands), "EBP") != 0 ||
      std::strcmp(STR(in[0].instructionHex), "55") != 0 || in[0].size != 1 || in[0].offset != 0)
    return 3;
  if (std::strcmp(STR(in[1].mnemonic), "MOV") != 0 || std::strcmp(STR(in[1].operands), "EBP, ESP") != 0 ||
      std::strcmp(STR(in[1].instructionHex), "8bec") != 0 || in[1].size != 2 || in[1].offset != 1)
    return 4;
  if (std::strcmp(STR(in[2].mnemonic), "RET") != 0 || in[2].operands.length != 0 || in[2].size != 1 ||
      in[2].offset != 3)
    return 5;

  std::memset(&ci, 0, sizeof ci);
  ci.code = code;
  ci.codeLen = 4;
  ci.dt = Decode32Bits;
  if (distorm_decompose(&ci, di, 16, &n) != DECRES_SUCCESS || n != 3) return 6;
  if (di[0].opcode != I_PUSH || di[0].opsNo != 1 || di[0].ops[0].type != O_REG ||
      di[0].ops[0].index != R_EBP)
    return 7;
  if (di[1].opcode != I_MOV || di[1].opsNo != 2 || di[1].ops[0].index != R_EBP ||
      di[1].ops[1].index != R_ESP)
    return 8;
  if (di[2].opcode != I_RET || di[2].opsNo != 0) return 9;

  if (distorm_decode(0, code64, 3, Decode64Bits, in, 16, &n) != DECRES_SUCCESS || n != 1) return 10;
  if (std::strcmp(STR(in[0].mnemonic), "MOV") != 0 || std::strcmp(STR(in[0].operands), "RBP, RSP") != 0 ||
      std::strcmp(STR(in[0].instructionHex), "4889e5") != 0)
    return 11;

  // MOV EAX, imm32 cut after two immediate bytes: B8 is undecodable, then 01 00 decodes alone.
  if (distorm_decode(0, trunc, 3, Decode32Bits, in, 16, &n) != DECRES_SUCCESS || n != 2) return 12;
  if (std::strcmp(STR(in[0].mnemonic), "DB 0xb8") != 0 || in[0].size != 1) return 13;
  if (std::strcmp(STR(in[1].mnemonic), "ADD") != 0 || in[1].offset != 1) return 14;

  std::puts("distorm ok");
  return 0;
}
