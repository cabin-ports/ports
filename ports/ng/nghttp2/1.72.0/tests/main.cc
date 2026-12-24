#define NGHTTP2_NO_SSIZE_T
#include <nghttp2/nghttp2.h>

#include <iostream>
#include <string>
#include <utility>
#include <vector>

using Headers = std::vector<std::pair<std::string, std::string>>;

static uint8_t *bytes(const std::string &text) {
  return reinterpret_cast<uint8_t *>(const_cast<char *>(text.data()));
}

// Compresses the headers, or returns nothing.
static std::vector<uint8_t> compress(nghttp2_hd_deflater *deflater,
                                     const Headers &headers) {
  std::vector<nghttp2_nv> fields;
  for (const auto &header : headers)
    fields.push_back({bytes(header.first), bytes(header.second),
                      header.first.size(), header.second.size(),
                      NGHTTP2_NV_FLAG_NONE});
  std::vector<uint8_t> block(
      nghttp2_hd_deflate_bound(deflater, fields.data(), fields.size()));
  const nghttp2_ssize length = nghttp2_hd_deflate_hd2(
      deflater, block.data(), block.size(), fields.data(), fields.size());
  block.resize(length > 0 ? static_cast<std::size_t>(length) : 0);
  return block;
}

static Headers decompress(nghttp2_hd_inflater *inflater,
                          const std::vector<uint8_t> &block) {
  Headers headers;
  const uint8_t *in = block.data();
  std::size_t left = block.size();
  for (;;) {
    nghttp2_nv field;
    int flags = 0;
    const nghttp2_ssize used =
        nghttp2_hd_inflate_hd3(inflater, &field, &flags, in, left, 1);
    if (used < 0)
      return Headers();
    in += used;
    left -= static_cast<std::size_t>(used);
    if (flags & NGHTTP2_HD_INFLATE_EMIT)
      headers.emplace_back(
          std::string(reinterpret_cast<char *>(field.name), field.namelen),
          std::string(reinterpret_cast<char *>(field.value), field.valuelen));
    if (flags & NGHTTP2_HD_INFLATE_FINAL)
      break;
    if (used == 0 && !(flags & NGHTTP2_HD_INFLATE_EMIT))
      return Headers();
  }
  nghttp2_hd_inflate_end_headers(inflater);
  return headers;
}

int main() {
  nghttp2_hd_deflater *deflater = nullptr;
  nghttp2_hd_inflater *inflater = nullptr;
  if (nghttp2_hd_deflate_new(&deflater, 4096) != 0 ||
      nghttp2_hd_inflate_new(&inflater) != 0)
    return 1;

  const Headers headers = {{":method", "GET"},
                           {":path", "/a/longer/path?with=a&query=string"},
                           {"x-custom", "a value outside the static table"}};
  const std::vector<uint8_t> first = compress(deflater, headers);
  const bool first_ok = decompress(inflater, first) == headers;
  // The second time, the dynamic table holds the custom field.
  const std::vector<uint8_t> second = compress(deflater, headers);
  const bool second_ok = decompress(inflater, second) == headers;

  nghttp2_hd_deflate_del(deflater);
  nghttp2_hd_inflate_del(inflater);
  if (!first_ok || !second_ok || second.size() >= first.size()) {
    std::cerr << "HPACK: " << first_ok << second_ok << ' ' << first.size()
              << " then " << second.size() << " bytes\n";
    return 1;
  }
  return 0;
}
