#include <raylib.h>
#include <raymath.h>

/* Upstream's examples choose their shaders by these. */
#if !defined(PLATFORM_DESKTOP) || !defined(GRAPHICS_API_OPENGL_33)
#error "upstream's public macros are missing"
#endif

#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

#define EXPECT(condition)                                                      \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "line %d: %s\n", __LINE__, #condition);                  \
      ++failures;                                                              \
    }                                                                          \
  } while (0)

/* An image drawn on the CPU survives a round trip through each format. */
static void images(void) {
  static const char *const formats[] = {".png", ".qoi"};
  Image image = GenImageColor(8, 4, BLUE);
  size_t i;
  ImageDrawRectangle(&image, 2, 1, 3, 2, RED);
  for (i = 0; i < sizeof(formats) / sizeof(formats[0]); ++i) {
    int size = 0;
    unsigned char *file;
    Image copy;
    if (strcmp(formats[i], ".png") != 0) {
      EXPECT(ExportImage(image, "raylib-test.qoi"));
      file = LoadFileData("raylib-test.qoi", &size);
      EXPECT(FileRemove("raylib-test.qoi") == 0);
    } else {
      file = ExportImageToMemory(image, formats[i], &size);
    }
    copy = LoadImageFromMemory(formats[i], file, size);
    EXPECT(copy.width == 8 && copy.height == 4);
    EXPECT(ColorIsEqual(GetImageColor(copy, 0, 0), BLUE));
    EXPECT(ColorIsEqual(GetImageColor(copy, 4, 2), RED));
    EXPECT(ColorIsEqual(GetImageColor(copy, 5, 2), BLUE));
    UnloadImage(copy);
    MemFree(file);
  }
  ImageResizeNN(&image, 16, 8);
  EXPECT(image.width == 16 && ColorIsEqual(GetImageColor(image, 9, 5), RED));
  UnloadImage(image);
}

/* Two 16-bit samples in a WAV file. */
static void waves(void) {
  static const unsigned char file[] = {
      'R',  'I',  'F', 'F', 40,   0,    0, 0, 'W', 'A',  'V', 'E',
      'f',  'm',  't', ' ', 16,   0,    0, 0, 1,   0,    1,   0,
      0x40, 0x1f, 0,   0,   0x80, 0x3e, 0, 0, 2,   0,    16,  0,
      'd',  'a',  't', 'a', 4,    0,    0, 0, 0,   0x40, 0,   0xc0};
  Wave wave = LoadWaveFromMemory(".wav", file, (int)sizeof(file));
  float *samples;
  EXPECT(IsWaveValid(wave));
  EXPECT(wave.frameCount == 2 && wave.sampleRate == 8000);
  WaveFormat(&wave, 8000, 32, 2);
  EXPECT(wave.channels == 2 && wave.sampleSize == 32);
  samples = LoadWaveSamples(wave);
  EXPECT(fabsf(samples[0] - 0.5f) < 0.001f && samples[1] == samples[0]);
  EXPECT(fabsf(samples[2] + 0.5f) < 0.001f);
  UnloadWaveSamples(samples);
  UnloadWave(wave);
}

static void data(void) {
  static const char text[] = "raylib raylib raylib raylib raylib raylib";
  int packed_size = 0;
  int size = 0;
  unsigned char *packed = CompressData((const unsigned char *)text,
                                       (int)sizeof(text), &packed_size);
  unsigned char *copy = DecompressData(packed, packed_size, &size);
  EXPECT(packed_size > 0 && packed_size < (int)sizeof(text));
  EXPECT(size == (int)sizeof(text) && memcmp(copy, text, sizeof(text)) == 0);
  MemFree(copy);
  MemFree(packed);
  EXPECT(ComputeCRC32((const unsigned char *)"123456789", 9) == 0xcbf43926u);
}

/* The box around a triangle, and a ray that hits it. */
static void models(void) {
  float vertices[] = {-1, 0, 0, 1, 0, 0, 0, 2, 0};
  Mesh mesh;
  BoundingBox box;
  Ray ray;
  RayCollision hit;
  memset(&mesh, 0, sizeof(mesh));
  mesh.vertexCount = 3;
  mesh.triangleCount = 1;
  mesh.vertices = vertices;
  box = GetMeshBoundingBox(mesh);
  EXPECT(box.min.x == -1 && box.max.y == 2);
  ray.direction = Vector3Zero();
  ray.direction.z = -1;
  ray.position = Vector3Scale(ray.direction, -5);
  ray.position.y = 1;
  hit = GetRayCollisionMesh(ray, mesh, MatrixIdentity());
  EXPECT(hit.hit && fabsf(hit.distance - 5) < 0.001f);
}

int main(void) {
  SetTraceLogLevel(LOG_WARNING);
  EXPECT(!IsWindowReady() && !IsAudioDeviceReady());
  EXPECT(strcmp(TextFormat("%s %d", TextToUpper("frame"), 7), "FRAME 7") == 0);
  images();
  waves();
  data();
  models();
  return failures != 0;
}
