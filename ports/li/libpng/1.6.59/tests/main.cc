#include <png.h>

#include <cstdio>
#include <cstring>
#include <vector>

#define CHECK(cond)                                                  \
  do {                                                               \
    if (!(cond)) {                                                   \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                      \
    }                                                                \
  } while (0)

int main() {
  const unsigned w = 5, h = 3;
  std::vector<unsigned char> pixels(w * h * 4);
  for (unsigned i = 0; i < pixels.size(); ++i) pixels[i] = static_cast<unsigned char>(i * 7 + 3);

  // Encode to memory with the simplified API.
  png_image wr;
  std::memset(&wr, 0, sizeof wr);
  wr.version = PNG_IMAGE_VERSION;
  wr.width = w;
  wr.height = h;
  wr.format = PNG_FORMAT_RGBA;
  png_alloc_size_t size = 0;
  CHECK(png_image_write_to_memory(&wr, nullptr, &size, 0, pixels.data(), 0, nullptr) != 0);
  CHECK(size > 8);
  std::vector<unsigned char> file(size);
  CHECK(png_image_write_to_memory(&wr, file.data(), &size, 0, pixels.data(), 0, nullptr) != 0);
  png_image_free(&wr);
  CHECK(png_sig_cmp(file.data(), 0, 8) == 0);

  // Decode it back.
  png_image rd;
  std::memset(&rd, 0, sizeof rd);
  rd.version = PNG_IMAGE_VERSION;
  CHECK(png_image_begin_read_from_memory(&rd, file.data(), size) != 0);
  CHECK(rd.width == w && rd.height == h);
  rd.format = PNG_FORMAT_RGBA;
  CHECK(PNG_IMAGE_SIZE(rd) == pixels.size());
  std::vector<unsigned char> back(PNG_IMAGE_SIZE(rd));
  CHECK(png_image_finish_read(&rd, nullptr, back.data(), 0, nullptr) != 0);
  CHECK(back == pixels);
  png_image_free(&rd);

  // Corrupt signature is rejected.
  file[1] ^= 0xff;
  std::memset(&rd, 0, sizeof rd);
  rd.version = PNG_IMAGE_VERSION;
  CHECK(png_image_begin_read_from_memory(&rd, file.data(), size) == 0);
  png_image_free(&rd);
  return 0;
}
