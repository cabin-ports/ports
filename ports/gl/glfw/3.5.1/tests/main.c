/* The platforms upstream builds for the system, and a hidden window of the
 * system's own platform.  A Linux machine without a display has none. */
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <stdio.h>
#include <string.h>

#define CHECK(condition)                                                 \
    do {                                                                 \
        if (!(condition)) {                                              \
            const char *error = NULL;                                    \
            glfwGetError(&error);                                        \
            fprintf(stderr, "line %d: %s (%s)\n", __LINE__, #condition,  \
                    error ? error : "no GLFW error");                    \
            return 1;                                                    \
        }                                                                \
    } while (0)

int main(void) {
    GLFWwindow *window;
    int major, minor, revision, width = 0, height = 0;
    glfwGetVersion(&major, &minor, &revision);
    CHECK(major == 3 && minor == 5 && revision == 1);
#if defined(__linux__)
    CHECK(glfwPlatformSupported(GLFW_PLATFORM_WAYLAND));
    CHECK(glfwPlatformSupported(GLFW_PLATFORM_X11));
    if (!glfwInit()) {
        const char *error = NULL;
        int unavailable = glfwGetError(&error) == GLFW_PLATFORM_UNAVAILABLE;
        fprintf(stderr, "glfwInit: %s\n", error ? error : "no GLFW error");
        return !unavailable;
    }
#elif defined(__APPLE__)
    CHECK(glfwPlatformSupported(GLFW_PLATFORM_COCOA));
    CHECK(glfwInit());
#else
    CHECK(glfwPlatformSupported(GLFW_PLATFORM_WIN32));
    CHECK(glfwInit());
#endif
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    window = glfwCreateWindow(320, 240, "cabin", NULL, NULL);
    CHECK(window != NULL);
    glfwGetWindowSize(window, &width, &height);
    CHECK(width == 320 && height == 240);
    glfwSetWindowTitle(window, "Gr\xc3\xbc\xc3\x9f" "e");
    CHECK(strcmp(glfwGetWindowTitle(window), "Gr\xc3\xbc\xc3\x9f" "e") == 0);
    CHECK(!glfwWindowShouldClose(window));
    glfwSetWindowShouldClose(window, GLFW_TRUE);
    glfwPollEvents();
    CHECK(glfwWindowShouldClose(window));
    glfwDestroyWindow(window);
    CHECK(glfwGetError(NULL) == GLFW_NO_ERROR);
    glfwTerminate();
    return 0;
}
