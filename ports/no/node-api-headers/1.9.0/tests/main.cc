#define BUILDING_NODE_EXTENSION
#include <node_api.h>

#include <cstddef>

// Distinct opaque handles let the callback replace the supplied exports.
static std::max_align_t handles[3];
static const auto expected_env = reinterpret_cast<napi_env>(&handles[0]);
static const auto expected_exports = reinterpret_cast<napi_value>(&handles[1]);
static const auto replacement = reinterpret_cast<napi_value>(&handles[2]);

static napi_value init(napi_env env, napi_value exports) {
    return env == expected_env && exports == expected_exports ? replacement : nullptr;
}

NAPI_MODULE(example, init)

int main() {
    node_api_addon_get_api_version_func version = node_api_module_get_api_version_v1;
    napi_addon_register_func start = napi_register_module_v1;
    return version() != 8 || start(expected_env, expected_exports) != replacement;
}
