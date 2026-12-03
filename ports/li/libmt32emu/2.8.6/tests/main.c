#include <mt32emu.h>

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond) \
  do { \
    if (!(cond)) { \
      printf("FAIL line %d: %s\n", __LINE__, #cond); \
      failures++; \
    } \
  } while (0)

int main(void) {
  mt32emu_report_handler_i rh = {NULL};
  mt32emu_context ctx;
  mt32emu_rom_info info;
  mt32emu_bit8u blank[1024];
  const char *ids[16];
  size_t machines;

  memset(blank, 0, sizeof blank);

  CHECK(strcmp(mt32emu_get_library_version_string(), "2.8.6") == 0);
  CHECK(mt32emu_get_library_version_int() == 0x020806u);

  ctx = mt32emu_create_context(rh, NULL);
  CHECK(ctx != NULL);
  if (ctx == NULL) {
    return 1;
  }
  CHECK(mt32emu_open_synth(ctx) == MT32EMU_RC_MISSING_ROMS);
  CHECK(!mt32emu_is_open(ctx));
  CHECK(mt32emu_add_rom_data(ctx, blank, sizeof blank, NULL) ==
        MT32EMU_RC_ROM_NOT_IDENTIFIED);
  mt32emu_free_context(ctx);

  memset(&info, 1, sizeof info);
  CHECK(mt32emu_identify_rom_data(&info, blank, sizeof blank, NULL) ==
        MT32EMU_RC_ROM_NOT_IDENTIFIED);
  CHECK(info.control_rom_id == NULL && info.pcm_rom_id == NULL);

  machines = mt32emu_get_machine_ids(NULL, 0);
  CHECK(machines > 0 && machines <= 16);
  CHECK(mt32emu_get_machine_ids(ids, 16) == machines && ids[0] != NULL);

  if (failures == 0) {
    puts("libmt32emu C OK");
  }
  return failures != 0;
}
