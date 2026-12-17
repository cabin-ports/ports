#define BUILDING_NODE_EXTENSION
#include <node_api.h>

#include <stdlib.h>

static int calls;

static napi_value init(napi_env env, napi_value exports) {
    ++calls;
    return env ? exports : NULL;
}

NAPI_MODULE(example, init)

int main(void) {
    node_api_addon_get_api_version_func version = node_api_module_get_api_version_v1;
    napi_addon_register_func start = napi_register_module_v1;
    if (version() != 8)
        return 1;

    /* Only the identity of each opaque handle matters. */
    napi_env env = malloc(1);
    napi_value exports = malloc(1);
    int failed = !env || !exports || start(env, exports) != exports ||
                 start(NULL, exports) != NULL || calls != 2;
    free(exports);
    free(env);
    return failed;
}
