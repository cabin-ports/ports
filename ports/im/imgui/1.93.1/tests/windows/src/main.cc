#define NOMINMAX
#include <windows.h>

#include <GL/gl.h>
#include <d3d10_1.h>
#include <d3d11.h>
#include <d3d12.h>
#include <d3d9.h>
#include <dxgi1_4.h>
#include <wrl/client.h>

#include <array>
#include <cstdio>
#include <cstring>

#include <imgui.h>
#include <imgui_impl_dx10.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_dx12.h>
#include <imgui_impl_dx9.h>
#include <imgui_impl_opengl2.h>
#include <imgui_impl_win32.h>

using Microsoft::WRL::ComPtr;

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM,
                                                             LPARAM);

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);             \
      return 1;                                                                \
    }                                                                          \
  } while (0)
#define CHECK_OK(call) CHECK(SUCCEEDED(call))

constexpr int size = 64;
constexpr float black[] = {0, 0, 0, 1};

struct Context {
  Context() {
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().DisplaySize = ImVec2(size, size);
  }
  ~Context() { ImGui::DestroyContext(); }
};

// Draws a red square at the top left.
static ImDrawData *draw() {
  ImGui::NewFrame();
  ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(8, 8), ImVec2(24, 24),
                                                IM_COL32(255, 0, 0, 255));
  ImGui::Render();
  return ImGui::GetDrawData();
}

// Takes the top row of blue, green, red, and alpha, and the bytes from each row
// to the one below.
static bool shows_square(const void *pixels, ptrdiff_t pitch) {
  const auto is = [=](int x, int y, std::array<unsigned char, 3> color) {
    return std::memcmp(static_cast<const char *>(pixels) + y * pitch + x * 4,
                       color.data(), color.size()) == 0;
  };
  return is(16, 16, {0, 0, 255}) && is(48, 16, {0, 0, 0}) &&
         is(16, 48, {0, 0, 0}) && is(48, 48, {0, 0, 0});
}

static int win32(HWND window) {
  Context context;
  CHECK(ImGui_ImplWin32_Init(window));
  ImGuiIO &io = ImGui::GetIO();
  io.Fonts->Build();
  ImGui_ImplWin32_NewFrame();
  CHECK(io.DisplaySize.x == 320 && io.DisplaySize.y == 200);
  ImGui_ImplWin32_WndProcHandler(window, WM_MOUSEMOVE, 0, MAKELPARAM(100, 50));
  ImGui::NewFrame();
  CHECK(io.MousePos.x == 100 && io.MousePos.y == 50);
  ImGui::EndFrame();
  ImGui_ImplWin32_Shutdown();
  return 0;
}

static int dx9(HWND window) {
  ComPtr<IDirect3D9> d3d;
  d3d.Attach(Direct3DCreate9(D3D_SDK_VERSION));
  CHECK(d3d);
  D3DPRESENT_PARAMETERS parameters{};
  parameters.Windowed = TRUE;
  parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
  ComPtr<IDirect3DDevice9> device;
  CHECK_OK(d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
                             D3DCREATE_SOFTWARE_VERTEXPROCESSING, &parameters,
                             &device));
  ComPtr<IDirect3DSurface9> target, copy;
  CHECK_OK(device->CreateRenderTarget(size, size, D3DFMT_A8R8G8B8,
                                      D3DMULTISAMPLE_NONE, 0, FALSE, &target,
                                      nullptr));
  CHECK_OK(device->CreateOffscreenPlainSurface(
      size, size, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &copy, nullptr));
  CHECK_OK(device->SetRenderTarget(0, target.Get()));
  CHECK_OK(device->Clear(0, nullptr, D3DCLEAR_TARGET,
                         D3DCOLOR_ARGB(255, 0, 0, 0), 1, 0));
  Context context;
  CHECK(ImGui_ImplDX9_Init(device.Get()));
  ImGui_ImplDX9_NewFrame();
  CHECK_OK(device->BeginScene());
  ImGui_ImplDX9_RenderDrawData(draw());
  CHECK_OK(device->EndScene());
  CHECK_OK(device->GetRenderTargetData(target.Get(), copy.Get()));
  D3DLOCKED_RECT pixels;
  CHECK_OK(copy->LockRect(&pixels, nullptr, D3DLOCK_READONLY));
  CHECK(shows_square(pixels.pBits, pixels.Pitch));
  ImGui_ImplDX9_Shutdown();
  return 0;
}

static int dx10() {
  ComPtr<ID3D10Device1> device;
  CHECK_OK(D3D10CreateDevice1(nullptr, D3D10_DRIVER_TYPE_WARP, nullptr, 0,
                              D3D10_FEATURE_LEVEL_10_0, D3D10_1_SDK_VERSION,
                              &device));
  D3D10_TEXTURE2D_DESC description{};
  description.Width = description.Height = size;
  description.MipLevels = description.ArraySize = 1;
  description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  description.SampleDesc.Count = 1;
  description.BindFlags = D3D10_BIND_RENDER_TARGET;
  ComPtr<ID3D10Texture2D> target, copy;
  CHECK_OK(device->CreateTexture2D(&description, nullptr, &target));
  description.Usage = D3D10_USAGE_STAGING;
  description.BindFlags = 0;
  description.CPUAccessFlags = D3D10_CPU_ACCESS_READ;
  CHECK_OK(device->CreateTexture2D(&description, nullptr, &copy));
  ComPtr<ID3D10RenderTargetView> view;
  CHECK_OK(device->CreateRenderTargetView(target.Get(), nullptr, &view));
  device->OMSetRenderTargets(1, view.GetAddressOf(), nullptr);
  device->ClearRenderTargetView(view.Get(), black);
  Context context;
  CHECK(ImGui_ImplDX10_Init(device.Get()));
  ImGui_ImplDX10_NewFrame();
  ImGui_ImplDX10_RenderDrawData(draw());
  device->CopyResource(copy.Get(), target.Get());
  D3D10_MAPPED_TEXTURE2D pixels;
  CHECK_OK(copy->Map(0, D3D10_MAP_READ, 0, &pixels));
  CHECK(shows_square(pixels.pData, pixels.RowPitch));
  ImGui_ImplDX10_Shutdown();
  return 0;
}

static int dx11() {
  ComPtr<ID3D11Device> device;
  ComPtr<ID3D11DeviceContext> commands;
  CHECK_OK(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr,
                             0, D3D11_SDK_VERSION, &device, nullptr,
                             &commands));
  D3D11_TEXTURE2D_DESC description{};
  description.Width = description.Height = size;
  description.MipLevels = description.ArraySize = 1;
  description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  description.SampleDesc.Count = 1;
  description.BindFlags = D3D11_BIND_RENDER_TARGET;
  ComPtr<ID3D11Texture2D> target, copy;
  CHECK_OK(device->CreateTexture2D(&description, nullptr, &target));
  description.Usage = D3D11_USAGE_STAGING;
  description.BindFlags = 0;
  description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
  CHECK_OK(device->CreateTexture2D(&description, nullptr, &copy));
  ComPtr<ID3D11RenderTargetView> view;
  CHECK_OK(device->CreateRenderTargetView(target.Get(), nullptr, &view));
  commands->OMSetRenderTargets(1, view.GetAddressOf(), nullptr);
  commands->ClearRenderTargetView(view.Get(), black);
  Context context;
  CHECK(ImGui_ImplDX11_Init(device.Get(), commands.Get()));
  ImGui_ImplDX11_NewFrame();
  ImGui_ImplDX11_RenderDrawData(draw());
  commands->CopyResource(copy.Get(), target.Get());
  D3D11_MAPPED_SUBRESOURCE pixels;
  CHECK_OK(commands->Map(copy.Get(), 0, D3D11_MAP_READ, 0, &pixels));
  CHECK(shows_square(pixels.pData, pixels.RowPitch));
  ImGui_ImplDX11_Shutdown();
  return 0;
}

static int dx12() {
  ComPtr<IDXGIFactory4> factory;
  CHECK_OK(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
  ComPtr<IDXGIAdapter> warp;
  CHECK_OK(factory->EnumWarpAdapter(IID_PPV_ARGS(&warp)));
  ComPtr<ID3D12Device> device;
  CHECK_OK(D3D12CreateDevice(warp.Get(), D3D_FEATURE_LEVEL_11_0,
                             IID_PPV_ARGS(&device)));
  const D3D12_COMMAND_QUEUE_DESC direct{};
  ComPtr<ID3D12CommandQueue> queue;
  CHECK_OK(device->CreateCommandQueue(&direct, IID_PPV_ARGS(&queue)));
  ComPtr<ID3D12CommandAllocator> allocator;
  CHECK_OK(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                          IID_PPV_ARGS(&allocator)));
  ComPtr<ID3D12GraphicsCommandList> commands;
  CHECK_OK(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                     allocator.Get(), nullptr,
                                     IID_PPV_ARGS(&commands)));

  D3D12_RESOURCE_DESC description{};
  description.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  description.Width = description.Height = size;
  description.DepthOrArraySize = description.MipLevels = 1;
  description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  description.SampleDesc.Count = 1;
  description.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
  D3D12_HEAP_PROPERTIES heap{};
  heap.Type = D3D12_HEAP_TYPE_DEFAULT;
  ComPtr<ID3D12Resource> target, copy;
  CHECK_OK(device->CreateCommittedResource(
      &heap, D3D12_HEAP_FLAG_NONE, &description,
      D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr, IID_PPV_ARGS(&target)));
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint;
  UINT64 bytes;
  device->GetCopyableFootprints(&description, 0, 1, 0, &footprint, nullptr,
                                nullptr, &bytes);
  D3D12_RESOURCE_DESC buffer{};
  buffer.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
  buffer.Width = bytes;
  buffer.Height = buffer.DepthOrArraySize = buffer.MipLevels = 1;
  buffer.SampleDesc.Count = 1;
  buffer.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  heap.Type = D3D12_HEAP_TYPE_READBACK;
  CHECK_OK(device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &buffer,
                                           D3D12_RESOURCE_STATE_COPY_DEST,
                                           nullptr, IID_PPV_ARGS(&copy)));

  D3D12_DESCRIPTOR_HEAP_DESC descriptors{};
  descriptors.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
  descriptors.NumDescriptors = 1;
  ComPtr<ID3D12DescriptorHeap> targets, textures;
  CHECK_OK(device->CreateDescriptorHeap(&descriptors, IID_PPV_ARGS(&targets)));
  descriptors.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
  descriptors.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
  CHECK_OK(device->CreateDescriptorHeap(&descriptors, IID_PPV_ARGS(&textures)));
  const D3D12_CPU_DESCRIPTOR_HANDLE view =
      targets->GetCPUDescriptorHandleForHeapStart();
  device->CreateRenderTargetView(target.Get(), nullptr, view);
  commands->OMSetRenderTargets(1, &view, FALSE, nullptr);
  commands->ClearRenderTargetView(view, black, 0, nullptr);

  Context context;
  ImGui_ImplDX12_InitInfo info;
  info.Device = device.Get();
  info.CommandQueue = queue.Get();
  info.NumFramesInFlight = 1;
  info.RTVFormat = description.Format;
  info.SrvDescriptorHeap = textures.Get();
  // The font's texture is the only one.
  info.SrvDescriptorAllocFn = [](ImGui_ImplDX12_InitInfo *init,
                                 D3D12_CPU_DESCRIPTOR_HANDLE *cpu,
                                 D3D12_GPU_DESCRIPTOR_HANDLE *gpu) {
    *cpu = init->SrvDescriptorHeap->GetCPUDescriptorHandleForHeapStart();
    *gpu = init->SrvDescriptorHeap->GetGPUDescriptorHandleForHeapStart();
  };
  info.SrvDescriptorFreeFn = [](ImGui_ImplDX12_InitInfo *,
                                D3D12_CPU_DESCRIPTOR_HANDLE,
                                D3D12_GPU_DESCRIPTOR_HANDLE) {};
  CHECK(ImGui_ImplDX12_Init(&info));
  ImGui_ImplDX12_NewFrame();
  commands->SetDescriptorHeaps(1, textures.GetAddressOf());
  ImGui_ImplDX12_RenderDrawData(draw(), commands.Get());

  D3D12_RESOURCE_BARRIER barrier{};
  barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
  barrier.Transition.pResource = target.Get();
  barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
  barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
  commands->ResourceBarrier(1, &barrier);
  D3D12_TEXTURE_COPY_LOCATION from{}, to{};
  from.pResource = target.Get();
  from.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  to.pResource = copy.Get();
  to.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  to.PlacedFootprint = footprint;
  commands->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
  CHECK_OK(commands->Close());
  ID3D12CommandList *const lists[] = {commands.Get()};
  queue->ExecuteCommandLists(1, lists);
  ComPtr<ID3D12Fence> fence;
  CHECK_OK(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
  CHECK_OK(queue->Signal(fence.Get(), 1));
  // Without an event, this waits.
  CHECK_OK(fence->SetEventOnCompletion(1, nullptr));
  void *pixels;
  CHECK_OK(copy->Map(0, nullptr, &pixels));
  CHECK(shows_square(pixels, footprint.Footprint.RowPitch));
  ImGui_ImplDX12_Shutdown();
  return 0;
}

// Windows' own OpenGL draws into a bitmap.
static int opengl2() {
  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(info.bmiHeader);
  info.bmiHeader.biWidth = info.bmiHeader.biHeight = size;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  const HDC dc = CreateCompatibleDC(nullptr);
  void *pixels;
  const HBITMAP bitmap =
      CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
  CHECK(bitmap);
  const HGDIOBJ previous = SelectObject(dc, bitmap);
  PIXELFORMATDESCRIPTOR format{};
  format.nSize = sizeof(format);
  format.nVersion = 1;
  format.dwFlags = PFD_DRAW_TO_BITMAP | PFD_SUPPORT_OPENGL;
  format.cColorBits = 32;
  CHECK(SetPixelFormat(dc, ChoosePixelFormat(dc, &format), &format));
  const HGLRC gl = wglCreateContext(dc);
  CHECK(wglMakeCurrent(dc, gl));
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  {
    Context context;
    CHECK(ImGui_ImplOpenGL2_Init());
    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplOpenGL2_RenderDrawData(draw());
    glFinish();
    // The bitmap's rows start at the bottom.
    constexpr int pitch = size * 4;
    CHECK(
        shows_square(static_cast<char *>(pixels) + (size - 1) * pitch, -pitch));
    ImGui_ImplOpenGL2_Shutdown();
  }
  wglMakeCurrent(nullptr, nullptr);
  wglDeleteContext(gl);
  SelectObject(dc, previous);
  DeleteObject(bitmap);
  DeleteDC(dc);
  return 0;
}

int main() {
  const HWND window =
      CreateWindowA("STATIC", "", WS_POPUP, 0, 0, 320, 200, nullptr, nullptr,
                    GetModuleHandle(nullptr), nullptr);
  CHECK(window);
  return win32(window) || dx9(window) || dx10() || dx11() || dx12() ||
         opengl2();
}
