#include <png.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#define CHECK(cond)                                                  \
  do {                                                               \
    if (!(cond)) {                                                   \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                      \
    }                                                                \
  } while (0)

typedef std::vector<unsigned char> Bytes;

static void on_error(png_structp, png_const_charp message) {
  std::fprintf(stderr, "libpng: %s\n", message);
  std::exit(1);
}

static void write_bytes(png_structp png, png_bytep data, size_t size) {
  Bytes* out = static_cast<Bytes*>(png_get_io_ptr(png));
  out->insert(out->end(), data, data + size);
}

static void flush_bytes(png_structp) {}

struct Reader {
  const Bytes* file;
  size_t pos;
};

static void read_bytes(png_structp png, png_bytep data, size_t size) {
  Reader* in = static_cast<Reader*>(png_get_io_ptr(png));
  if (size > in->file->size() - in->pos) png_error(png, "read past the end");
  std::memcpy(data, in->file->data() + in->pos, size);
  in->pos += size;
}

static Bytes pattern(size_t size, unsigned seed) {
  Bytes bytes(size);
  for (size_t i = 0; i < size; ++i) {
    seed = seed * 1103515245u + 12345u;
    bytes[i] = static_cast<unsigned char>(seed >> 16);
  }
  return bytes;
}

// Encodes 8-bit rows, filtering every row with the one `filter`.
static Bytes encode(int color_type, int filter, unsigned w, unsigned h, const Bytes& rows,
                    const std::vector<png_color>& palette, const Bytes& alpha) {
  png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, on_error, nullptr);
  png_infop info = png_create_info_struct(png);
  Bytes file;
  png_set_write_fn(png, &file, write_bytes, flush_bytes);
  png_set_IHDR(png, info, w, h, 8, color_type, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT,
               PNG_FILTER_TYPE_DEFAULT);
  if (!palette.empty()) png_set_PLTE(png, info, palette.data(), static_cast<int>(palette.size()));
  if (!alpha.empty()) png_set_tRNS(png, info, alpha.data(), static_cast<int>(alpha.size()), nullptr);
  png_set_filter(png, PNG_FILTER_TYPE_BASE, filter);
  png_write_info(png, info);
  for (unsigned y = 0; y < h; ++y) png_write_row(png, rows.data() + y * (rows.size() / h));
  png_write_end(png, nullptr);
  png_destroy_write_struct(&png, &info);
  return file;
}

// Decodes to 8-bit RGB, or to RGBA when the image has alpha or a tRNS chunk.
static Bytes decode(const Bytes& file, unsigned w, unsigned h, unsigned channels) {
  png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, on_error, nullptr);
  png_infop info = png_create_info_struct(png);
  Reader in = {&file, 0};
  png_set_read_fn(png, &in, read_bytes);
  png_read_info(png, info);
  png_set_expand(png);
  png_read_update_info(png, info);
  if (png_get_image_width(png, info) != w || png_get_image_height(png, info) != h ||
      png_get_rowbytes(png, info) != w * channels)
    png_error(png, "unexpected image layout");
  Bytes pixels(w * h * channels);
  for (unsigned y = 0; y < h; ++y) png_read_row(png, pixels.data() + y * w * channels, nullptr);
  png_read_end(png, nullptr);
  png_destroy_read_struct(&png, &info, nullptr);
  return pixels;
}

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

  // Every row filter at 3 and 4 bytes per pixel, the sizes the SSE2 and NEON
  // filters handle. 19 pixels is no multiple of the NEON palette expansion's
  // steps of 4 and 8, so the C loop finishes each row.
  const unsigned fw = 19, fh = 6;
  const int filters[] = {PNG_FILTER_NONE, PNG_FILTER_SUB, PNG_FILTER_UP, PNG_FILTER_AVG,
                         PNG_FILTER_PAETH};
  for (unsigned channels = 3; channels <= 4; ++channels) {
    const Bytes rows = pattern(fw * fh * channels, channels);
    const int color_type = channels == 3 ? PNG_COLOR_TYPE_RGB : PNG_COLOR_TYPE_RGB_ALPHA;
    for (int filter : filters)
      CHECK(decode(encode(color_type, filter, fw, fh, rows, {}, {}), fw, fh, channels) == rows);
  }

  // Palette expansion to RGB and, with a tRNS chunk, to RGBA: the paths the
  // NEON palette code replaces. Entries past the chunk's 100 are opaque.
  std::vector<png_color> palette(256);
  for (unsigned i = 0; i < 256; ++i) {
    palette[i].red = static_cast<png_byte>(i * 3 + 1);
    palette[i].green = static_cast<png_byte>(255 - i);
    palette[i].blue = static_cast<png_byte>(i * 7 + 5);
  }
  const Bytes alpha = pattern(100, 7);
  const Bytes indices = pattern(fw * fh, 9);
  Bytes rgb, rgba;
  for (unsigned char index : indices) {
    const png_byte color[] = {palette[index].red, palette[index].green, palette[index].blue};
    rgb.insert(rgb.end(), color, color + 3);
    rgba.insert(rgba.end(), color, color + 3);
    rgba.push_back(index < alpha.size() ? alpha[index] : 255);
  }
  CHECK(decode(encode(PNG_COLOR_TYPE_PALETTE, PNG_FILTER_NONE, fw, fh, indices, palette, {}), fw, fh, 3) == rgb);
  CHECK(decode(encode(PNG_COLOR_TYPE_PALETTE, PNG_FILTER_NONE, fw, fh, indices, palette, alpha), fw, fh, 4) ==
        rgba);

  return 0;
}
