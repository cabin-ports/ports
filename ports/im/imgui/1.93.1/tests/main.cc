#include <cstdio>
#include <string>

#include <imgui.h>
#include <imgui_impl_null.h>
#include <imgui_impl_opengl3.h>
#include <imgui_stdlib.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);             \
      return 1;                                                                \
    }                                                                          \
  } while (0)

// The null renderer never starts OpenGL, so this only makes the linker take
// the OpenGL 3 backend and what it needs.
bool (*volatile opengl3_init)(const char *) = ImGui_ImplOpenGL3_Init;

struct Ui {
  int clicks = 0;
  bool focus_name = false;
  ImVec2 button_center;
  std::string name;
};

static void frame(Ui &ui) {
  ImGui_ImplNull_NewFrame();
  ImGui::NewFrame();
  ImGui::SetNextWindowPos(ImVec2(10, 10));
  ImGui::SetNextWindowSize(ImVec2(400, 200));
  ImGui::Begin("window");
  if (ImGui::Button("count"))
    ++ui.clicks;
  const ImVec2 min = ImGui::GetItemRectMin(), max = ImGui::GetItemRectMax();
  ui.button_center = ImVec2((min.x + max.x) / 2, (min.y + max.y) / 2);
  if (ui.focus_name) {
    ImGui::SetKeyboardFocusHere();
    ui.focus_name = false;
  }
  ImGui::InputText("name", &ui.name);
  ImGui::End();
  ImGui::Render();
  ImGui_ImplNullRender_RenderDrawData(ImGui::GetDrawData());
}

int main() {
  CHECK(opengl3_init != nullptr);
  CHECK(IMGUI_CHECKVERSION());
  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  CHECK(ImGui_ImplNull_Init());

  Ui ui;
  frame(ui);
  frame(ui);
  const ImDrawData *data = ImGui::GetDrawData();
  CHECK(data != nullptr && data->Valid);
  CHECK(data->CmdLists.Size > 0 && data->TotalVtxCount > 0);
  CHECK(ui.clicks == 0);

  // A press and a release over the button are one click.
  io.AddMousePosEvent(ui.button_center.x, ui.button_center.y);
  frame(ui);
  io.AddMouseButtonEvent(0, true);
  frame(ui);
  CHECK(ui.clicks == 0);
  io.AddMouseButtonEvent(0, false);
  frame(ui);
  frame(ui);
  CHECK(ui.clicks == 1);

  // Typed text reaches the std::string, which grows to hold it.
  std::string expected;
  for (int i = 0; i < 20; ++i)
    expected += "caf\xc3\xa9 ";
  ui.focus_name = true;
  frame(ui);
  frame(ui);
  io.AddInputCharactersUTF8(expected.c_str());
  for (int i = 0; i < 4; ++i)
    frame(ui);
  CHECK(ui.name == expected);

  ImGui_ImplNull_Shutdown();
  ImGui::DestroyContext();
  return 0;
}
