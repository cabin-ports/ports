#include <cpr/cpr.h>

#include <cpr/cprver.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

static int failures = 0;

#define EXPECT(condition)                                                      \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::cerr << "line " << __LINE__ << ": " << #condition << '\n';          \
      ++failures;                                                              \
    }                                                                          \
  } while (0)

static cpr::Url file_url(const std::filesystem::path &path) {
  std::string url = "file://";
  const std::string name = path.generic_string();
  if (name.empty() || name[0] != '/')
    url += '/';
  for (const char c : name)
    url += c == '/' || c == ':' ? std::string(1, c)
                                : std::string(cpr::util::urlEncode({&c, 1}));
  return cpr::Url{url};
}

int main() {
  EXPECT(std::string(CPR_VERSION) == "1.15.1");
  EXPECT(CPR_VERSION_NUM == 0x010f01);

  const std::filesystem::path first =
      std::filesystem::current_path() / "cpr-first.txt";
  const std::filesystem::path second =
      std::filesystem::current_path() / "cpr-second.txt";
  std::ofstream(first, std::ios::binary) << "the first file";
  std::ofstream(second, std::ios::binary) << "the second file";

  const cpr::Response one = cpr::Get(file_url(first));
  EXPECT(one.error.code == cpr::ErrorCode::OK);
  EXPECT(one.text == "the first file");
  EXPECT(one.downloaded_bytes == 14);

  // Two transfers at once, and two on the thread pool.
  const std::vector<cpr::Response> both =
      cpr::MultiGet(std::tuple{file_url(first)}, std::tuple{file_url(second)});
  EXPECT(both.size() == 2 && both[0].text == "the first file" &&
         both[1].text == "the second file");
  cpr::AsyncResponse later = cpr::GetAsync(file_url(second));
  std::string streamed;
  cpr::AsyncResponse chunks = cpr::GetAsync(
      file_url(first),
      cpr::WriteCallback{[&streamed](std::string_view data, intptr_t) {
        streamed += data;
        return true;
      }});
  EXPECT(later.get().text == "the second file");
  EXPECT(chunks.get().error.code == cpr::ErrorCode::OK);
  EXPECT(streamed == "the first file");

  std::filesystem::remove(first);
  std::filesystem::remove(second);
  EXPECT(cpr::Get(file_url(first)).error.code ==
         cpr::ErrorCode::FILE_COULDNT_READ_FILE);

  // Only a library built with OpenSSL has this function.
  EXPECT(cpr::sslctx_function_load_ca_cert_from_buffer(
             nullptr, nullptr, nullptr) == CURLE_ABORTED_BY_CALLBACK);

  const cpr::CurlHolder holder;
  EXPECT((cpr::Parameters{{"q", "a b&c"}, {"n", "1"}}.GetContent(holder)) ==
         "q=a%20b%26c&n=1");
  return failures != 0;
}
