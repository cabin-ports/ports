#include <openjpeg.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);             \
      return 1;                                                                \
    }                                                                          \
  } while (0)

struct Buffer {
  std::vector<char> bytes;
  std::size_t position = 0;
};

using Stream = std::unique_ptr<opj_stream_t, decltype(&opj_stream_destroy)>;
using Codec = std::unique_ptr<opj_codec_t, decltype(&opj_destroy_codec)>;
using Image = std::unique_ptr<opj_image_t, decltype(&opj_image_destroy)>;

static Stream open(Buffer &buffer, bool reads) {
  Stream stream(opj_stream_default_create(reads), opj_stream_destroy);
  buffer.position = 0;
  opj_stream_set_user_data(stream.get(), &buffer, nullptr);
  opj_stream_set_user_data_length(stream.get(), buffer.bytes.size());
  opj_stream_set_read_function(
      stream.get(), [](void *out, OPJ_SIZE_T size, void *data) {
        auto &in = *static_cast<Buffer *>(data);
        size = std::min<OPJ_SIZE_T>(size, in.bytes.size() - in.position);
        if (size == 0)
          return static_cast<OPJ_SIZE_T>(-1);
        std::memcpy(out, in.bytes.data() + in.position, size);
        in.position += size;
        return size;
      });
  opj_stream_set_write_function(
      stream.get(), [](void *in, OPJ_SIZE_T size, void *data) {
        auto &out = *static_cast<Buffer *>(data);
        out.bytes.resize(std::max(out.bytes.size(), out.position + size));
        std::memcpy(out.bytes.data() + out.position, in, size);
        out.position += size;
        return size;
      });
  opj_stream_set_seek_function(stream.get(),
                               [](OPJ_OFF_T position, void *data) -> OPJ_BOOL {
                                 static_cast<Buffer *>(data)->position =
                                     static_cast<std::size_t>(position);
                                 return OPJ_TRUE;
                               });
  opj_stream_set_skip_function(stream.get(), [](OPJ_OFF_T count, void *data) {
    static_cast<Buffer *>(data)->position += static_cast<std::size_t>(count);
    return count;
  });
  return stream;
}

// Writes a 16-bit image in tiles and reads one region of it back.
int main() {
  constexpr OPJ_UINT32 size = 200;
  const auto sample = [](OPJ_UINT32 x, OPJ_UINT32 y) {
    return static_cast<OPJ_INT32>((x * 321 + y * 123) & 0xffff);
  };
  opj_image_cmptparm_t layout{};
  layout.dx = layout.dy = 1;
  layout.w = layout.h = size;
  layout.prec = 16;
  Image image(opj_image_create(1, &layout, OPJ_CLRSPC_GRAY), opj_image_destroy);
  CHECK(image);
  image->x1 = image->y1 = size;
  for (OPJ_UINT32 i = 0; i < size * size; ++i)
    image->comps[0].data[i] = sample(i % size, i / size);

  Buffer buffer;
  {
    opj_cparameters_t parameters;
    opj_set_default_encoder_parameters(&parameters);
    parameters.tile_size_on = OPJ_TRUE;
    parameters.cp_tdx = parameters.cp_tdy = 64;
    Codec codec(opj_create_compress(OPJ_CODEC_J2K), opj_destroy_codec);
    CHECK(opj_setup_encoder(codec.get(), &parameters, image.get()));
    const Stream stream = open(buffer, false);
    CHECK(opj_start_compress(codec.get(), image.get(), stream.get()));
    CHECK(opj_encode(codec.get(), stream.get()));
    CHECK(opj_end_compress(codec.get(), stream.get()));
  }

  opj_dparameters_t parameters;
  opj_set_default_decoder_parameters(&parameters);
  Codec codec(opj_create_decompress(OPJ_CODEC_J2K), opj_destroy_codec);
  CHECK(opj_setup_decoder(codec.get(), &parameters));
  const Stream stream = open(buffer, true);
  opj_image_t *header = nullptr;
  CHECK(opj_read_header(stream.get(), codec.get(), &header));
  const Image region(header, opj_image_destroy);
  CHECK(region->x1 == size && region->y1 == size);
  CHECK(opj_set_decode_area(codec.get(), region.get(), 50, 60, 150, 140));
  CHECK(opj_decode(codec.get(), stream.get(), region.get()));
  CHECK(region->comps[0].w == 100 && region->comps[0].h == 80);
  for (OPJ_UINT32 i = 0; i < 100 * 80; ++i)
    CHECK(region->comps[0].data[i] == sample(50 + i % 100, 60 + i / 100));
  return 0;
}
