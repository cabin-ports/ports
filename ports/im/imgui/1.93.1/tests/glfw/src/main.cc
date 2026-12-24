#include <cstdio>
#include <cstring>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);             \
      return 1;                                                                \
    }                                                                          \
  } while (0)

static void frame() {
  glfwPollEvents();
  ImGui_ImplGlfw_NewFrame();
  ImGui::NewFrame();
  ImGui::Render();
}

int main() {
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
  CHECK(glfwInit());
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  GLFWwindow *window = glfwCreateWindow(320, 240, "t", nullptr, nullptr);
  CHECK(window);
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
  CHECK(ImGui_ImplGlfw_InitForOther(window, true));
  frame();
  CHECK(io.DisplaySize.x == 320 && io.DisplaySize.y == 240);
  glfwSetWindowSize(window, 400, 300);
  frame();
  CHECK(io.DisplaySize.x == 400 && io.DisplaySize.y == 300);
  ImGui::SetClipboardText("copied");
  CHECK(std::strcmp(glfwGetClipboardString(nullptr), "copied") == 0);
  ImGui_ImplGlfw_MouseButtonCallback(window, GLFW_MOUSE_BUTTON_LEFT, GLFW_PRESS, 0);
  frame();
  CHECK(ImGui::IsMouseDown(0));
  std::fprintf(stderr, "%s\n", io.BackendPlatformName);
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  glfwTerminate();
  return 0;
}
