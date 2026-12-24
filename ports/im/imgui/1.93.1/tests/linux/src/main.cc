#define GL_GLEXT_PROTOTYPES
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/gl.h>
#include <GL/glext.h>

#include <array>
#include <cstdio>
#include <vector>

#include <imgui.h>
#include <imgui_impl_opengl2.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);             \
      return 1;                                                                \
    }                                                                          \
  } while (0)

constexpr int size = 64;

// Draws a red square at the top left of a framebuffer that no display shows.
int main() {
  const EGLDisplay display = eglGetPlatformDisplay(
      EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
  CHECK(eglInitialize(display, nullptr, nullptr));
  CHECK(eglBindAPI(EGL_OPENGL_API));
  const EGLint attributes[] = {EGL_SURFACE_TYPE, 0, EGL_RENDERABLE_TYPE,
                               EGL_OPENGL_BIT, EGL_NONE};
  EGLConfig config;
  EGLint configs;
  CHECK(eglChooseConfig(display, attributes, &config, 1, &configs));
  CHECK(configs == 1);
  const EGLContext gl =
      eglCreateContext(display, config, EGL_NO_CONTEXT, nullptr);
  CHECK(eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, gl));
  GLuint frame, color;
  glGenFramebuffers(1, &frame);
  glBindFramebuffer(GL_FRAMEBUFFER, frame);
  glGenRenderbuffers(1, &color);
  glBindRenderbuffer(GL_RENDERBUFFER, color);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, size, size);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                            GL_RENDERBUFFER, color);
  CHECK(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);

  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.DisplaySize = ImVec2(size, size);
  CHECK(ImGui_ImplOpenGL2_Init());
  ImGui_ImplOpenGL2_NewFrame();
  ImGui::NewFrame();
  ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(8, 8), ImVec2(24, 24),
                                                IM_COL32(255, 0, 0, 255));
  ImGui::Render();
  ImGui_ImplOpenGL2_RenderDrawData(ImGui::GetDrawData());

  std::vector<std::array<unsigned char, 4>> pixels(size * size);
  // OpenGL's rows start at the bottom.
  for (int y = 0; y < size; ++y)
    glReadPixels(0, size - 1 - y, size, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                 &pixels[y * size]);
  const std::array<unsigned char, 4> black{0, 0, 0, 255}, red{255, 0, 0, 255};
  CHECK(pixels[16 * size + 16] == red);
  CHECK(pixels[16 * size + 48] == black);
  CHECK(pixels[48 * size + 16] == black);
  CHECK(pixels[48 * size + 48] == black);

  ImGui_ImplOpenGL2_Shutdown();
  ImGui::DestroyContext();
  eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
  eglDestroyContext(display, gl);
  eglTerminate(display);
  return 0;
}
