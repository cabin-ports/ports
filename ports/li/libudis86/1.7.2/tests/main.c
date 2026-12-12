/* Decodes x86 byte strings and checks length, mnemonic, address, hex and the
   Intel and AT&T text; reference strings follow upstream's tests/asm. */
#include <udis86.h>

#include <stdio.h>
#include <string.h>

static int fails;

static void expect(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", what);
        fails++;
    }
}

/* Decodes the first instruction of code and returns its Intel text. */
static const char *first(ud_t *u, int mode, const uint8_t *code, size_t n, unsigned *len)
{
    ud_init(u);
    ud_set_mode(u, mode);
    ud_set_syntax(u, UD_SYN_INTEL);
    ud_set_input_buffer(u, code, n);
    *len = ud_disassemble(u);
    return ud_insn_asm(u);
}

int main(void)
{
    static const uint8_t mov32[] = {0x89, 0xC8};
    static const uint8_t disp[] = {0x67, 0x66, 0x8B, 0x40, 0xF0};
    static const uint8_t sib[] = {0x4C, 0x03, 0x84, 0x98, 0x00, 0x00, 0x00, 0x80};
    static const uint8_t push[] = {0x6A, 0xFF};
    static const uint8_t nop[] = {0x90};
    static const uint8_t bad[] = {0x0F};
    static const uint8_t two[] = {0x90, 0x89, 0xC8, 0xC3};
    ud_t u;
    unsigned len;

    expect("mov32 text", strcmp(first(&u, 32, mov32, sizeof mov32, &len), "mov eax, ecx") == 0);
    expect("mov32 length", len == 2);
    expect("mov32 mnemonic", ud_insn_mnemonic(&u) == UD_Imov);
    expect("mov32 hex", strcmp(ud_insn_hex(&u), "89c8") == 0);

    expect("disp text", strcmp(first(&u, 64, disp, sizeof disp, &len), "mov ax, [eax-0x10]") == 0);
    expect("disp length", len == 5);
    expect("sib text",
           strcmp(first(&u, 64, sib, sizeof sib, &len), "add r8, [rax+rbx*4-0x80000000]") == 0);
    expect("sib length", len == 8);
    expect("push sext", strcmp(first(&u, 64, push, sizeof push, &len), "push 0xffffffffffffffff") == 0);
    expect("nop", first(&u, 32, nop, sizeof nop, &len) && len == 1 && ud_insn_mnemonic(&u) == UD_Inop);

    first(&u, 32, bad, sizeof bad, &len);
    expect("invalid", ud_insn_mnemonic(&u) == UD_Iinvalid);

    ud_init(&u);
    ud_set_mode(&u, 32);
    ud_set_syntax(&u, UD_SYN_ATT);
    ud_set_pc(&u, 0x1000);
    ud_set_input_buffer(&u, mov32, sizeof mov32);
    ud_disassemble(&u);
    expect("att text", strcmp(ud_insn_asm(&u), "mov %ecx, %eax") == 0);

    ud_init(&u);
    ud_set_mode(&u, 32);
    ud_set_syntax(&u, UD_SYN_INTEL);
    ud_set_pc(&u, 0x1000);
    ud_set_input_buffer(&u, two, sizeof two);
    expect("seq 1", ud_disassemble(&u) == 1 && ud_insn_off(&u) == 0x1000);
    expect("seq 2", ud_disassemble(&u) == 2 && ud_insn_off(&u) == 0x1001
                        && strcmp(ud_insn_asm(&u), "mov eax, ecx") == 0);
    expect("seq 3", ud_disassemble(&u) == 1 && ud_insn_mnemonic(&u) == UD_Iret);
    expect("seq end", ud_disassemble(&u) == 0);

    if (fails == 0)
        puts("ok");
    return fails != 0;
}
