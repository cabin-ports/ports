#define GL_SILENCE_DEPRECATION
#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>

#include <array>
#include <cstdio>
#include <cstring>
#include <vector>

#include <imgui.h>
#include <imgui_impl_metal.h>
#include <imgui_impl_metal4.h>
#include <imgui_impl_opengl2.h>
#include <imgui_impl_osx.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition);             \
      return 1;                                                                \
    }                                                                          \
  } while (0)

constexpr int size = 64;
using Pixels = std::vector<std::array<unsigned char, 4>>;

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

static bool shows_square(const Pixels &pixels) {
  const std::array<unsigned char, 4> black{0, 0, 0, 255}, red{255, 0, 0, 255};
  return pixels[16 * size + 16] == red && pixels[16 * size + 48] == black &&
         pixels[48 * size + 16] == black && pixels[48 * size + 48] == black;
}

static id<MTLTexture> render_target(id<MTLDevice> device) {
  MTLTextureDescriptor *descriptor = [MTLTextureDescriptor
      texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                   width:size
                                  height:size
                               mipmapped:NO];
  descriptor.usage = MTLTextureUsageRenderTarget;
  descriptor.storageMode = MTLStorageModePrivate;
  return [device newTextureWithDescriptor:descriptor];
}

static int metal(id<MTLDevice> device) {
  Context context;
  CHECK(ImGui_ImplMetal_Init(device));
  id<MTLTexture> target = render_target(device);
  MTLRenderPassDescriptor *pass = [MTLRenderPassDescriptor new];
  pass.colorAttachments[0].texture = target;
  pass.colorAttachments[0].loadAction = MTLLoadActionClear;
  pass.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 1);
  pass.colorAttachments[0].storeAction = MTLStoreActionStore;

  id<MTLCommandBuffer> commands = [[device newCommandQueue] commandBuffer];
  id<MTLRenderCommandEncoder> render =
      [commands renderCommandEncoderWithDescriptor:pass];
  ImGui_ImplMetal_NewFrame(pass);
  ImGui_ImplMetal_RenderDrawData(draw(), commands, render);
  [render endEncoding];

  Pixels pixels(size * size);
  const NSUInteger bytes = pixels.size() * 4;
  id<MTLBuffer> buffer =
      [device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
  id<MTLBlitCommandEncoder> copy = [commands blitCommandEncoder];
  [copy copyFromTexture:target
                   sourceSlice:0
                   sourceLevel:0
                  sourceOrigin:MTLOriginMake(0, 0, 0)
                    sourceSize:MTLSizeMake(size, size, 1)
                      toBuffer:buffer
             destinationOffset:0
        destinationBytesPerRow:size * 4
      destinationBytesPerImage:bytes];
  [copy endEncoding];
  [commands commit];
  [commands waitUntilCompleted];
  CHECK(commands.status == MTLCommandBufferStatusCompleted);
  std::memcpy(pixels.data(), buffer.contents, bytes);
  CHECK(shows_square(pixels));
  ImGui_ImplMetal_Shutdown();
  return 0;
}

API_AVAILABLE(macos(26.0))
static int metal4(id<MTLDevice> device) {
  Context context;
  id<MTL4CommandQueue> queue = [device newMTL4CommandQueue];
  CHECK(ImGui_ImplMetal4_Init(device, queue, 1));
  id<MTLTexture> target = render_target(device);
  Pixels pixels(size * size);
  const NSUInteger bytes = pixels.size() * 4;
  id<MTLBuffer> buffer =
      [device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
  id<MTLResidencySet> resident =
      [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new]
                                      error:nil];
  [resident addAllocation:target];
  [resident addAllocation:buffer];
  [resident commit];
  [queue addResidencySet:resident];

  MTL4RenderPassDescriptor *pass = [MTL4RenderPassDescriptor new];
  pass.colorAttachments[0].texture = target;
  pass.colorAttachments[0].loadAction = MTLLoadActionClear;
  pass.colorAttachments[0].clearColor = MTLClearColorMake(0, 0, 0, 1);
  pass.colorAttachments[0].storeAction = MTLStoreActionStore;

  id<MTL4CommandAllocator> allocator = [device newCommandAllocator];
  id<MTL4CommandBuffer> commands = [device newCommandBuffer];
  [commands beginCommandBufferWithAllocator:allocator];
  id<MTL4RenderCommandEncoder> render =
      [commands renderCommandEncoderWithDescriptor:pass];
  ImGui_ImplMetal4_NewFrame(pass, 0);
  ImGui_ImplMetal4_RenderDrawData(draw(), commands, render);
  [render endEncoding];
  id<MTL4ComputeCommandEncoder> copy = [commands computeCommandEncoder];
  [copy barrierAfterQueueStages:MTLStageFragment
                   beforeStages:MTLStageBlit
              visibilityOptions:MTL4VisibilityOptionDevice];
  [copy copyFromTexture:target
                   sourceSlice:0
                   sourceLevel:0
                  sourceOrigin:MTLOriginMake(0, 0, 0)
                    sourceSize:MTLSizeMake(size, size, 1)
                      toBuffer:buffer
             destinationOffset:0
        destinationBytesPerRow:size * 4
      destinationBytesPerImage:bytes];
  [copy endEncoding];
  [commands endCommandBuffer];
  [queue commit:&commands count:1];
  id<MTLSharedEvent> done = [device newSharedEvent];
  [queue signalEvent:done value:1];
  CHECK([done waitUntilSignaledValue:1 timeoutMS:60000]);
  std::memcpy(pixels.data(), buffer.contents, bytes);
  CHECK(shows_square(pixels));
  ImGui_ImplMetal4_Shutdown();
  return 0;
}

static int opengl2() {
  const CGLPixelFormatAttribute attributes[] = {
      kCGLPFAAllowOfflineRenderers, static_cast<CGLPixelFormatAttribute>(0)};
  CGLPixelFormatObj format;
  CGLContextObj gl;
  GLint formats;
  CHECK(CGLChoosePixelFormat(attributes, &format, &formats) == kCGLNoError);
  CHECK(CGLCreateContext(format, nullptr, &gl) == kCGLNoError);
  CGLSetCurrentContext(gl);
  GLuint frame, color;
  glGenFramebuffersEXT(1, &frame);
  glBindFramebufferEXT(GL_FRAMEBUFFER_EXT, frame);
  glGenRenderbuffersEXT(1, &color);
  glBindRenderbufferEXT(GL_RENDERBUFFER_EXT, color);
  glRenderbufferStorageEXT(GL_RENDERBUFFER_EXT, GL_RGBA8, size, size);
  glFramebufferRenderbufferEXT(GL_FRAMEBUFFER_EXT, GL_COLOR_ATTACHMENT0_EXT,
                               GL_RENDERBUFFER_EXT, color);
  CHECK(glCheckFramebufferStatusEXT(GL_FRAMEBUFFER_EXT) ==
        GL_FRAMEBUFFER_COMPLETE_EXT);
  glClearColor(0, 0, 0, 1);
  glClear(GL_COLOR_BUFFER_BIT);
  {
    Context context;
    CHECK(ImGui_ImplOpenGL2_Init());
    ImGui_ImplOpenGL2_NewFrame();
    ImGui_ImplOpenGL2_RenderDrawData(draw());
    Pixels pixels(size * size);
    // OpenGL's rows start at the bottom.
    for (int y = 0; y < size; ++y)
      glReadPixels(0, size - 1 - y, size, 1, GL_RGBA, GL_UNSIGNED_BYTE,
                   &pixels[y * size]);
    CHECK(shows_square(pixels));
    ImGui_ImplOpenGL2_Shutdown();
  }
  CGLSetCurrentContext(nullptr);
  CGLDestroyContext(gl);
  CGLDestroyPixelFormat(format);
  return 0;
}

// A view outside any window gets an event that names none.
static int osx() {
  Context context;
  [NSApplication sharedApplication];
  NSView *view = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 320, 200)];
  CHECK(ImGui_ImplOSX_Init(view));
  [NSApp sendEvent:[NSEvent mouseEventWithType:NSEventTypeLeftMouseDown
                                      location:NSZeroPoint
                                 modifierFlags:0
                                     timestamp:0
                                  windowNumber:0
                                       context:nil
                                   eventNumber:0
                                    clickCount:1
                                      pressure:1]];
  ImGuiIO &io = ImGui::GetIO();
  io.Fonts->Build();
  ImGui_ImplOSX_NewFrame(view);
  // A view has a scale only in a window.
  io.DisplayFramebufferScale = ImVec2(1, 1);
  ImGui::NewFrame();
  CHECK(io.DisplaySize.x == 320 && io.DisplaySize.y == 200);
  CHECK(io.MouseDown[0]);
  ImGui::EndFrame();
  ImGui_ImplOSX_Shutdown();
  return 0;
}

int main() {
  @autoreleasepool {
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (!device)
      std::puts("no Metal device");
    else if (metal(device))
      return 1;
    if (@available(macOS 26.0, *)) {
      if (![device supportsFamily:MTLGPUFamilyMetal4])
        std::puts("no Metal 4 device");
      else if (metal4(device))
        return 1;
    }
    return opengl2() || osx();
  }
}
