#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>

#ifdef SDL_PLATFORM_MACOS
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#endif

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "line %d: %s: %s\n", __LINE__, #condition,               \
              SDL_GetError());                                                 \
      return 1;                                                                \
    }                                                                          \
  } while (0)

/* Whether the library was built with a driver.  Prints all of them. */
static bool has(const char *kind, int count, const char *(SDLCALL *get)(int),
                const char *driver) {
  bool found = false;
  int i;
  for (i = 0; i < count; i++) {
    printf("%s driver: %s\n", kind, get(i));
    found |= SDL_strcmp(get(i), driver) == 0;
  }
  return found;
}

#define VIDEO(driver)                                                          \
  has("video", SDL_GetNumVideoDrivers(), SDL_GetVideoDriver, driver)
#define AUDIO(driver)                                                          \
  has("audio", SDL_GetNumAudioDrivers(), SDL_GetAudioDriver, driver)
#define RENDER(driver)                                                         \
  has("render", SDL_GetNumRenderDrivers(), SDL_GetRenderDriver, driver)
#define GPU(driver) has("gpu", SDL_GetNumGPUDrivers(), SDL_GetGPUDriver, driver)

/* The backends that need the platform's own libraries are part of the build.
 * On Linux they depend on the installed development files. */
static int native_drivers(void) {
  CHECK(RENDER("vulkan") && GPU("vulkan"));
#if defined(SDL_PLATFORM_WINDOWS)
  CHECK(VIDEO("windows") && AUDIO("wasapi"));
  CHECK(RENDER("direct3d12") && GPU("direct3d12"));
#elif defined(SDL_PLATFORM_MACOS)
  CHECK(VIDEO("cocoa") && AUDIO("coreaudio"));
  CHECK(RENDER("metal") && GPU("metal"));
#else
  CHECK(VIDEO("x11") || VIDEO("wayland"));
#endif
  return 0;
}

/* Draws a rectangle into a window that needs no display. */
static int draw(void) {
  SDL_Window *window;
  SDL_Renderer *renderer;
  SDL_Surface *pixels;
  SDL_FRect rect = {8, 8, 16, 16};
  SDL_Event event;
  Uint8 r, g, b, a;
  bool shown = false;

  CHECK(SDL_CreateWindowAndRenderer("test", 64, 32, 0, &window, &renderer));
  CHECK(SDL_SetRenderDrawColor(renderer, 10, 20, 30, 255));
  CHECK(SDL_RenderClear(renderer));
  CHECK(SDL_SetRenderDrawColor(renderer, 200, 100, 50, 255));
  CHECK(SDL_RenderFillRect(renderer, &rect));
  CHECK((pixels = SDL_RenderReadPixels(renderer, NULL)) != NULL);
  CHECK(pixels->w == 64 && pixels->h == 32);
  CHECK(SDL_ReadSurfacePixel(pixels, 12, 12, &r, &g, &b, &a));
  CHECK(r == 200 && g == 100 && b == 50);
  CHECK(SDL_ReadSurfacePixel(pixels, 40, 12, &r, &g, &b, &a));
  CHECK(r == 10 && g == 20 && b == 30);
  SDL_DestroySurface(pixels);
  CHECK(SDL_RenderPresent(renderer));

  while (SDL_PollEvent(&event))
    shown |= event.type == SDL_EVENT_WINDOW_SHOWN;
  CHECK(shown);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  return 0;
}

/* Saves an image as PNG and reads it back. */
static int png(void) {
  SDL_Surface *image = SDL_CreateSurface(5, 3, SDL_PIXELFORMAT_RGBA32), *copy;
  SDL_IOStream *file = SDL_IOFromDynamicMem();
  Uint8 r, g, b, a;

  CHECK(image && file);
  CHECK(SDL_WriteSurfacePixel(image, 4, 2, 1, 2, 3, 128));
  CHECK(SDL_SavePNG_IO(image, file, false));
  CHECK(SDL_SeekIO(file, 0, SDL_IO_SEEK_SET) == 0);
  CHECK((copy = SDL_LoadPNG_IO(file, true)) != NULL);
  CHECK(copy->w == 5 && copy->h == 3);
  CHECK(SDL_ReadSurfacePixel(copy, 4, 2, &r, &g, &b, &a));
  CHECK(r == 1 && g == 2 && b == 3 && a == 128);
  SDL_DestroySurface(copy);
  SDL_DestroySurface(image);
  return 0;
}

/* Converts one second of silence between two formats. */
static int resample(void) {
  static const Sint16 silence[22050];
  const SDL_AudioSpec from = {SDL_AUDIO_S16, 1, 22050};
  const SDL_AudioSpec to = {SDL_AUDIO_F32, 2, 44100};
  SDL_AudioStream *stream = SDL_CreateAudioStream(&from, &to);

  CHECK(stream);
  CHECK(SDL_PutAudioStreamData(stream, silence, sizeof silence));
  CHECK(SDL_FlushAudioStream(stream));
  CHECK(SDL_GetAudioStreamAvailable(stream) ==
        (int)(44100 * 2 * sizeof(float)));
  SDL_DestroyAudioStream(stream);
  return 0;
}

static int SDLCALL post(void *semaphore) {
  SDL_SignalSemaphore((SDL_Semaphore *)semaphore);
  return 42;
}

static int threads(void) {
  SDL_Semaphore *semaphore = SDL_CreateSemaphore(0);
  SDL_Thread *thread = SDL_CreateThread(post, "post", semaphore);
  int status = 0;

  CHECK(semaphore && thread);
  CHECK(SDL_WaitSemaphoreTimeout(semaphore, 10000));
  SDL_WaitThread(thread, &status);
  CHECK(status == 42);
  SDL_DestroySemaphore(semaphore);
  return 0;
}

/* Starts a program in another directory and reads what it prints. */
static int processes(void) {
#ifndef SDL_PLATFORM_WINDOWS
  const char *arguments[] = {"/bin/sh", "-c", "pwd", NULL};
  const SDL_PropertiesID options = SDL_CreateProperties();
  SDL_Process *process;
  char *output;
  int code = -1;
  CHECK(SDL_SetPointerProperty(options, SDL_PROP_PROCESS_CREATE_ARGS_POINTER,
                               (void *)arguments));
  CHECK(SDL_SetStringProperty(
      options, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, "/"));
  CHECK(SDL_SetNumberProperty(options, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER,
                              SDL_PROCESS_STDIO_APP));
  process = SDL_CreateProcessWithProperties(options);
  CHECK(process);
  output = SDL_ReadProcess(process, NULL, &code);
  CHECK(output && SDL_strcmp(output, "/\n") == 0 && code == 0);
  SDL_free(output);
  SDL_DestroyProcess(process);
  SDL_DestroyProperties(options);
#endif
  return 0;
}

#ifdef SDL_PLATFORM_MACOS
/* The program starts on a macOS without these two, as upstream's does. */
static int weak_frameworks(void) {
  const struct mach_header_64 *header =
      (const struct mach_header_64 *)_dyld_get_image_header(0);
  const char *at = (const char *)(header + 1);
  bool haptics = false, types = false;
  uint32_t i;
  for (i = 0; i < header->ncmds; i++) {
    const struct load_command *command = (const struct load_command *)at;
    if (command->cmd == LC_LOAD_WEAK_DYLIB) {
      const char *name =
          at + ((const struct dylib_command *)at)->dylib.name.offset;
      haptics |= SDL_strstr(name, "/CoreHaptics.framework/") != NULL;
      types |= SDL_strstr(name, "/UniformTypeIdentifiers.framework/") != NULL;
    }
    at += command->cmdsize;
  }
  CHECK(haptics && types);
  return 0;
}
#endif

int main(int argc, char *argv[]) {
  (void)argc;
  (void)argv;
  CHECK(SDL_GetVersion() == SDL_VERSION);
  CHECK(SDL_VERSION == SDL_VERSIONNUM(3, 4, 22));
  if (native_drivers())
    return 1;
#ifdef SDL_PLATFORM_MACOS
  if (weak_frameworks())
    return 1;
#endif
  /* Also where the environment asks for others. */
  CHECK(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy",
                                SDL_HINT_OVERRIDE));
  CHECK(SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy",
                                SDL_HINT_OVERRIDE));
  CHECK(SDL_SetHintWithPriority(SDL_HINT_RENDER_DRIVER, "software",
                                SDL_HINT_OVERRIDE));
  CHECK(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO));
  if (draw() || png() || resample() || threads() || processes())
    return 1;
  SDL_Quit();
  return 0;
}
