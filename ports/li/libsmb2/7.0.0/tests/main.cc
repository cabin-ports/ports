#include <smb2/smb2.h>
#include <smb2/libsmb2.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
  }
}

bool same(const char* got, const char* want) {
  return got != nullptr && std::strcmp(got, want) == 0;
}

}  // namespace

int main() {
  smb2_context* smb2 = smb2_init_context();
  if (smb2 == nullptr) {
    std::fprintf(stderr, "FAIL: smb2_init_context\n");
    return 1;
  }

  smb2_url* url = smb2_parse_url(smb2, "smb://CORP;alice@fileserver/docs/reports/q3.txt");
  check(url != nullptr, "parse a URL with domain, user and path");
  if (url != nullptr) {
    check(same(url->domain, "CORP"), "domain");
    check(same(url->user, "alice"), "user");
    check(same(url->server, "fileserver"), "server");
    check(same(url->share, "docs"), "share");
    check(same(url->path, "reports/q3.txt"), "path");
    smb2_destroy_url(url);
  }

  url = smb2_parse_url(smb2, "smb://fileserver/public");
  check(url != nullptr, "parse a URL with a share only");
  if (url != nullptr) {
    check(url->domain == nullptr && url->user == nullptr, "no domain or user");
    check(same(url->server, "fileserver"), "share-only server");
    check(same(url->share, "public"), "share-only share");
    check(url->path == nullptr, "share-only path");
    smb2_destroy_url(url);
  }

  check(smb2_parse_url(smb2, "smb://fileserver") == nullptr, "URL without a share");
  check(same(smb2_get_error(smb2), "Wrong URL format"), "error for a URL without a share");
  check(smb2_parse_url(smb2, "http://fileserver/docs") == nullptr, "URL of another scheme");
  check(same(smb2_get_error(smb2), "URL does not start with 'smb://'"), "error for another scheme");

  smb2_timeval tv{};
  tv.tv_sec = 1;
  tv.tv_usec = 500000;
  check(smb2_timeval_to_win(&tv) == UINT64_C(116444736015000000), "timeval to FILETIME");
  smb2_timeval back{};
  smb2_win_to_timeval(UINT64_C(116444736015000000), &back);
  check(back.tv_sec == 1 && back.tv_usec == 500000, "FILETIME to timeval");
  smb2_win_to_timeval(UINT64_C(116444735995000000), &back);
  check(back.tv_sec == -1 && back.tv_usec == 500000, "FILETIME before 1970 to timeval");

  check(same(nterror_to_str(SMB2_STATUS_ACCESS_DENIED), "STATUS_ACCESS_DENIED"), "nterror_to_str");
  check(nterror_to_errno(SMB2_STATUS_ACCESS_DENIED) == EACCES, "STATUS_ACCESS_DENIED to EACCES");
  check(nterror_to_errno(SMB2_STATUS_OBJECT_NAME_NOT_FOUND) == ENOENT,
        "STATUS_OBJECT_NAME_NOT_FOUND to ENOENT");

  // A context that never connected has no socket.
  check(smb2_get_fd(smb2) == static_cast<t_socket>(-1), "smb2_get_fd before connecting");
#ifdef _WIN32
  // The library is built with t_socket as winsock's SOCKET.
  static_assert(sizeof(t_socket) == sizeof(SOCKET), "t_socket is SOCKET");
#endif

  smb2_destroy_context(smb2);
  if (failures == 0) {
    std::printf("libsmb2 consumer test passed\n");
  }
  return failures == 0 ? 0 : 1;
}
