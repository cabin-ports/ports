#include <smb2/smb2.h>
#include <smb2/libsmb2.h>

#include <string.h>

int main(void) {
  struct smb2_context *ctx = smb2_init_context();
  if (ctx == NULL) {
    return 1;
  }

  struct smb2_url *url = smb2_parse_url(ctx, "smb://server/share?sec=ntlmssp");
  int ok = url && url->share && strcmp(url->share, "share") == 0;
  if (url) {
    smb2_destroy_url(url);
  }
  smb2_destroy_context(ctx);
  return ok ? 0 : 1;
}
