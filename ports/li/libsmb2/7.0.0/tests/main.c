#include <smb2/smb2.h>
#include <smb2/libsmb2.h>

#include <errno.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
  if (!ok) {
    fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

static int same(const char *got, const char *want) {
  return got != NULL && strcmp(got, want) == 0;
}

int main(void) {
  struct smb2_context *smb2 = smb2_init_context();
  struct smb2_url *url;
  struct smb2_timeval tv;
  struct smb2_timeval back;

  if (smb2 == NULL) {
    fprintf(stderr, "FAIL: smb2_init_context\n");
    return 1;
  }

  url = smb2_parse_url(smb2, "smb://CORP;alice@fileserver/docs/reports/q3.txt");
  check(url != NULL, "parse a URL with domain, user and path");
  if (url != NULL) {
    check(same(url->domain, "CORP"), "domain");
    check(same(url->user, "alice"), "user");
    check(same(url->server, "fileserver"), "server");
    check(same(url->share, "docs"), "share");
    check(same(url->path, "reports/q3.txt"), "path");
    smb2_destroy_url(url);
  }

  url = smb2_parse_url(smb2, "smb://fileserver/public");
  check(url != NULL, "parse a URL with a share only");
  if (url != NULL) {
    check(url->domain == NULL && url->user == NULL, "no domain or user");
    check(same(url->server, "fileserver"), "share-only server");
    check(same(url->share, "public"), "share-only share");
    check(url->path == NULL, "share-only path");
    smb2_destroy_url(url);
  }

  check(smb2_parse_url(smb2, "smb://fileserver") == NULL, "URL without a share");
  check(same(smb2_get_error(smb2), "Wrong URL format"), "error for a URL without a share");
  check(smb2_parse_url(smb2, "http://fileserver/docs") == NULL, "URL of another scheme");
  check(same(smb2_get_error(smb2), "URL does not start with 'smb://'"), "error for another scheme");

  tv.tv_sec = 1;
  tv.tv_usec = 500000;
  check(smb2_timeval_to_win(&tv) == 116444736015000000ULL, "timeval to FILETIME");
  smb2_win_to_timeval(116444736015000000ULL, &back);
  check(back.tv_sec == 1 && back.tv_usec == 500000, "FILETIME to timeval");
  smb2_win_to_timeval(116444735995000000ULL, &back);
  check(back.tv_sec == -1 && back.tv_usec == 500000, "FILETIME before 1970 to timeval");

  check(same(nterror_to_str(SMB2_STATUS_ACCESS_DENIED), "STATUS_ACCESS_DENIED"), "nterror_to_str");
  check(nterror_to_errno(SMB2_STATUS_ACCESS_DENIED) == EACCES, "STATUS_ACCESS_DENIED to EACCES");
  check(nterror_to_errno(SMB2_STATUS_OBJECT_NAME_NOT_FOUND) == ENOENT, "STATUS_OBJECT_NAME_NOT_FOUND to ENOENT");

  /* A context that never connected has no socket. */
  check(smb2_get_fd(smb2) == (t_socket)-1, "smb2_get_fd before connecting");
#ifdef _WIN32
  /* The library is built with t_socket as winsock's SOCKET. */
  check(sizeof(t_socket) == sizeof(SOCKET), "t_socket is SOCKET");
#endif

  smb2_destroy_context(smb2);
  if (failures == 0) {
    printf("libsmb2 consumer test passed\n");
  }
  return failures == 0 ? 0 : 1;
}
