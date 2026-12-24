// The null platform, which needs no display: a window, its callbacks, and
// the clipboard.
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <cstdio>
#include <cstring>

struct Sizes {
    int calls, width, height;
};

static void on_size(GLFWwindow *window, int width, int height) {
    Sizes *sizes = static_cast<Sizes *>(glfwGetWindowUserPointer(window));
    sizes->calls++;
    sizes->width = width;
    sizes->height = height;
}

static int fail(const char *what) {
    const char *error = NULL;
    glfwGetError(&error);
    std::fprintf(stderr, "%s failed (%s)\n", what, error ? error : "no GLFW error");
    return 1;
}

int main() {
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_NULL);
    if (!glfwInit() || glfwGetPlatform() != GLFW_PLATFORM_NULL) return fail("glfwInit");

    int monitors = 0;
    if (!glfwGetMonitors(&monitors) || monitors != 1) return fail("glfwGetMonitors");

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    GLFWwindow *window = glfwCreateWindow(320, 240, "cabin", NULL, NULL);
    if (!window) return fail("glfwCreateWindow");
    Sizes sizes = {0, 0, 0};
    glfwSetWindowUserPointer(window, &sizes);
    glfwSetWindowSizeCallback(window, on_size);
    glfwSetWindowSize(window, 400, 300);
    if (sizes.calls != 1 || sizes.width != 400 || sizes.height != 300)
        return fail("glfwSetWindowSize");

    glfwSetClipboardString(window, "clipboard");
    const char *text = glfwGetClipboardString(window);
    if (!text || std::strcmp(text, "clipboard") != 0) return fail("glfwGetClipboardString");

    glfwSetTime(100.0);
    if (glfwGetTime() < 100.0) return fail("glfwGetTime");

    glfwDestroyWindow(window);
    if (glfwGetError(NULL) != GLFW_NO_ERROR) return fail("a call");
    glfwTerminate();
    return 0;
}
