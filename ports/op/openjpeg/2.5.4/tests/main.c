#include <openjpeg.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "line %d: %s\n", __LINE__, #condition);                  \
      return 1;                                                                \
    }                                                                          \
  } while (0)

enum { width = 97, height = 61, components = 3 };

typedef struct {
  unsigned char bytes[1 << 16];
  size_t size, position;
} Buffer;

static OPJ_SIZE_T read_buffer(void *out, OPJ_SIZE_T size, void *data) {
  Buffer *buffer = data;
  const size_t left = buffer->size - buffer->position;
  if (left == 0)
    return (OPJ_SIZE_T)-1;
  if (size > left)
    size = left;
  memcpy(out, buffer->bytes + buffer->position, size);
  buffer->position += size;
  return size;
}

static OPJ_SIZE_T write_buffer(void *in, OPJ_SIZE_T size, void *data) {
  Buffer *buffer = data;
  if (size > sizeof(buffer->bytes) - buffer->position)
    return (OPJ_SIZE_T)-1;
  memcpy(buffer->bytes + buffer->position, in, size);
  buffer->position += size;
  if (buffer->position > buffer->size)
    buffer->size = buffer->position;
  return size;
}

static OPJ_BOOL seek_buffer(OPJ_OFF_T position, void *data) {
  Buffer *buffer = data;
  if (position < 0 || (size_t)position > sizeof(buffer->bytes))
    return OPJ_FALSE;
  buffer->position = (size_t)position;
  return OPJ_TRUE;
}

static OPJ_OFF_T skip_buffer(OPJ_OFF_T count, void *data) {
  Buffer *buffer = data;
  return seek_buffer((OPJ_OFF_T)buffer->position + count, data) ? count : -1;
}

static opj_stream_t *open_buffer(Buffer *buffer, OPJ_BOOL reads) {
  opj_stream_t *stream = opj_stream_default_create(reads);
  buffer->position = 0;
  opj_stream_set_user_data(stream, buffer, NULL);
  opj_stream_set_user_data_length(stream, buffer->size);
  opj_stream_set_read_function(stream, read_buffer);
  opj_stream_set_write_function(stream, write_buffer);
  opj_stream_set_seek_function(stream, seek_buffer);
  opj_stream_set_skip_function(stream, skip_buffer);
  return stream;
}

static void report(const char *message, void *data) {
  (void)data;
  fputs(message, stderr);
}

static int sample(int component, int x, int y) {
  return (x * (component + 1) + y * 2 + (x * y) % 7) & 255;
}

/* Writes a color image and reads it back with two threads.  No sample may
 * differ by more than `tolerance`. */
static int round_trip(OPJ_CODEC_FORMAT format, int irreversible,
                      int tolerance) {
  static Buffer buffer;
  opj_image_cmptparm_t layout[components];
  opj_cparameters_t encoder;
  opj_dparameters_t decoder;
  opj_image_t *image, *result = NULL;
  opj_codec_t *codec;
  opj_stream_t *stream;
  int c, i;

  memset(layout, 0, sizeof(layout));
  for (c = 0; c < components; ++c) {
    layout[c].dx = layout[c].dy = 1;
    layout[c].w = width;
    layout[c].h = height;
    layout[c].prec = 8;
  }
  image = opj_image_create(components, layout, OPJ_CLRSPC_SRGB);
  CHECK(image != NULL);
  image->x1 = width;
  image->y1 = height;
  for (c = 0; c < components; ++c)
    for (i = 0; i < width * height; ++i)
      image->comps[c].data[i] = sample(c, i % width, i / width);

  opj_set_default_encoder_parameters(&encoder);
  encoder.irreversible = irreversible;
  encoder.tcp_mct = 1;
  codec = opj_create_compress(format);
  CHECK(opj_set_error_handler(codec, report, NULL));
  CHECK(opj_setup_encoder(codec, &encoder, image));
  memset(&buffer, 0, sizeof(buffer));
  stream = open_buffer(&buffer, OPJ_FALSE);
  CHECK(opj_start_compress(codec, image, stream));
  CHECK(opj_encode(codec, stream));
  CHECK(opj_end_compress(codec, stream));
  opj_stream_destroy(stream);
  opj_destroy_codec(codec);
  opj_image_destroy(image);
  CHECK(buffer.size > 0);

  opj_set_default_decoder_parameters(&decoder);
  codec = opj_create_decompress(format);
  CHECK(opj_set_error_handler(codec, report, NULL));
  CHECK(opj_setup_decoder(codec, &decoder));
  CHECK(opj_codec_set_threads(codec, 2));
  stream = open_buffer(&buffer, OPJ_TRUE);
  CHECK(opj_read_header(stream, codec, &result));
  CHECK(opj_decode(codec, stream, result));
  CHECK(opj_end_decompress(codec, stream));
  CHECK(result->numcomps == components);
  for (c = 0; c < components; ++c) {
    CHECK(result->comps[c].w == width && result->comps[c].h == height);
    for (i = 0; i < width * height; ++i)
      CHECK(abs(result->comps[c].data[i] - sample(c, i % width, i / width)) <=
            tolerance);
  }
  opj_stream_destroy(stream);
  opj_destroy_codec(codec);
  opj_image_destroy(result);
  return 0;
}

int main(void) {
  CHECK(strcmp(opj_version(), "2.5.4") == 0);
  CHECK(opj_has_thread_support());
  CHECK(opj_get_num_cpus() >= 1);
  return round_trip(OPJ_CODEC_J2K, 0, 0) || round_trip(OPJ_CODEC_JP2, 0, 0) ||
         round_trip(OPJ_CODEC_JP2, 1, 2);
}
