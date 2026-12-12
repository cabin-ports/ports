#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <optional>
#include <string>

#if defined(_MSC_VER) && defined(_M_X64)
#include <intrin.h>
#elif defined(__x86_64__)
#include <cpuid.h>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#endif

#include "Luau/BuiltinDefinitions.h"
#include "Luau/CodeGen.h"
#include "Luau/Config.h"
#include "Luau/Frontend.h"
#include "Luau/Parser.h"
#include "Luau/Require.h"
#include "lua.h"
#include "luacode.h"
#include "luacodegen.h"
#include "luajitinliner.h"
#include "lualib.h"

static int failures = 0;

static void check(bool ok, const char* what)
{
    if (!ok)
    {
        fprintf(stderr, "FAIL: %s\n", what);
        failures++;
    }
}

// Compiles source and pushes the loaded chunk; returns luau_load's result.
static int load(lua_State* L, const char* source)
{
    size_t size = 0;
    char* bytecode = luau_compile(source, strlen(source), nullptr, &size);
    int status = luau_load(L, "=test", bytecode, size, 0);
    free(bytecode);
    return status;
}

static std::string top(lua_State* L)
{
    const char* s = lua_tostring(L, -1);
    std::string r = s ? s : "<not a string>";
    lua_pop(L, 1);
    return r;
}

static const char* const kProduct = "local function f(a: number, b: number): number return a * b end return f(6, 7)";

static void testVm()
{
    lua_State* L = luaL_newstate();
    luaL_openlibs(L);

    check(load(L, kProduct) == 0, "load product");
    check(lua_pcall(L, 0, 1, 0) == LUA_OK, "run product");
    check(lua_tonumber(L, -1) == 42, "product is 42");
    lua_pop(L, 1);

    check(load(L, "local t = {} for i = 1, 5 do t[i] = i * i end return table.concat(t, ',')") == 0, "load concat");
    check(lua_pcall(L, 0, 1, 0) == LUA_OK, "run concat");
    check(top(L) == "1,4,9,16,25", "concat result");

    check(load(L, "return +") != 0, "syntax error rejected by luau_load");
    std::string syntax = top(L);
    printf("syntax error: %s\n", syntax.c_str());
    check(syntax == "test:1: Expected identifier when parsing expression, got '+'", "syntax error message");

    check(load(L, "error('boom')") == 0, "load error");
    check(lua_pcall(L, 0, 0, 0) == LUA_ERRRUN, "runtime error status");
    std::string runtime = top(L);
    printf("runtime error: %s\n", runtime.c_str());
    check(runtime == "test:1: boom", "runtime error message");

    lua_close(L);
}

// The hosts where CodeGen/src/CodeGen.cpp:194-234 and CodeBlockUnwind.cpp:183-197
// support native code generation.
static bool codegenExpected()
{
#if (defined(__linux__) || defined(__APPLE__) || defined(_WIN32)) && (defined(__x86_64__) || defined(_M_X64))
    int cpuinfo[4] = {};
#ifdef _MSC_VER
    __cpuid(cpuinfo, 1);
#else
    __cpuid(1, cpuinfo[0], cpuinfo[1], cpuinfo[2], cpuinfo[3]);
#endif
    return (cpuinfo[2] & (1 << 28)) != 0; // AVX
#elif defined(__APPLE__) && defined(__aarch64__)
    char ver[256];
    size_t verLength = sizeof(ver);
    return sysctlbyname("kern.osrelease", ver, &verLength, NULL, 0) == 0 && atoi(ver) >= 22; // macOS 13
#elif defined(__linux__) && defined(__aarch64__)
    return true;
#else
    return false;
#endif
}

static void testCodeGen()
{
    check(luau_codegen_supported() == codegenExpected(), "native code generation supported where upstream supports it");
    if (!luau_codegen_supported())
    {
        printf("native code generation not supported here\n");
        return;
    }

    lua_State* L = luaL_newstate();
    luau_codegen_create(L);
    luau_enable_jit_inliner(L);
    luaL_openlibs(L);

    check(load(L, "local function fib(n) if n < 2 then return n end return fib(n - 1) + fib(n - 2) end return fib(20)") == 0,
        "load fib");
    Luau::CodeGen::CompilationStats stats;
    Luau::CodeGen::CompilationResult result = Luau::CodeGen::compile(L, -1, Luau::CodeGen::CodeGen_ColdFunctions, &stats);
    check(!result.hasErrors(), "native compile succeeded");
    printf("functions compiled: %u of %u\n", stats.functionsCompiled, stats.functionsTotal);
    check(stats.functionsTotal == 2 && stats.functionsCompiled == 2, "both functions compiled natively");
    check(stats.nativeCodeSizeBytes > 0, "native code emitted");
    check(lua_pcall(L, 0, 1, 0) == LUA_OK, "run fib");
    check(lua_tonumber(L, -1) == 6765, "fib(20) is 6765");
    lua_pop(L, 1);

    lua_close(L);
}

static void testRequire()
{
    lua_State* L = luaL_newstate();
    luaL_openlibs(L);

    // Navigation finds nothing: only registered modules resolve.
    luaopen_require(
        L,
        [](luarequire_Configuration* c)
        {
            c->is_require_allowed = [](lua_State*, void*, const char*)
            {
                return true;
            };
            c->reset = [](lua_State*, void*, const char*)
            {
                return NAVIGATE_NOT_FOUND;
            };
            c->jump_to_alias = [](lua_State*, void*, const char*)
            {
                return NAVIGATE_NOT_FOUND;
            };
            c->to_parent = [](lua_State*, void*)
            {
                return NAVIGATE_NOT_FOUND;
            };
            c->to_child = [](lua_State*, void*, const char*)
            {
                return NAVIGATE_NOT_FOUND;
            };
            c->is_module_present = [](lua_State*, void*)
            {
                return false;
            };
            c->get_chunkname = [](lua_State*, void*, char*, size_t, size_t*)
            {
                return WRITE_FAILURE;
            };
            c->get_loadname = [](lua_State*, void*, char*, size_t, size_t*)
            {
                return WRITE_FAILURE;
            };
            c->get_cache_key = [](lua_State*, void*, char*, size_t, size_t*)
            {
                return WRITE_FAILURE;
            };
            c->get_config_status = [](lua_State*, void*)
            {
                return CONFIG_ABSENT;
            };
            c->get_alias = [](lua_State*, void*, const char*, char*, size_t, size_t*)
            {
                return WRITE_FAILURE;
            };
            c->load = [](lua_State*, void*, const char*, const char*, const char*)
            {
                return 0;
            };
        },
        nullptr
    );

    lua_pushcfunction(L, luarequire_registermodule, "registermodule");
    lua_pushstring(L, "@Answer");
    check(load(L, "return { value = 42 }") == 0, "load module");
    check(lua_pcall(L, 0, 1, 0) == LUA_OK, "run module");
    check(lua_pcall(L, 2, 0, 0) == LUA_OK, "register module");

    check(load(L, "return require('@answer').value") == 0, "load require");
    check(lua_pcall(L, 0, 1, 0) == LUA_OK, "run require");
    check(lua_tonumber(L, -1) == 42, "registered module is required case-insensitively");
    lua_pop(L, 1);

    lua_close(L);
}

static void testAst()
{
    Luau::Allocator allocator;
    Luau::AstNameTable names(allocator);

    const char* good = "local x = 1 + 2";
    Luau::ParseResult ok = Luau::Parser::parse(good, strlen(good), names, allocator);
    check(ok.errors.empty(), "no parse errors");
    check(ok.root->body.size == 1, "one statement");
    Luau::AstStatLocal* local = ok.root->body.data[0]->as<Luau::AstStatLocal>();
    check(local && local->vars.size == 1 && strcmp(local->vars.data[0]->name.value, "x") == 0, "local x");
    check(local && local->values.size == 1 && local->values.data[0]->is<Luau::AstExprBinary>(), "binary initializer");

    const char* bad = "local = 1";
    Luau::ParseResult err = Luau::Parser::parse(bad, strlen(bad), names, allocator);
    check(err.errors.size() == 1, "one parse error");
    if (!err.errors.empty())
    {
        printf("parse error: %s at column %u\n", err.errors[0].getMessage().c_str(), err.errors[0].getLocation().begin.column);
        check(err.errors[0].getMessage() == "Expected identifier when parsing variable name, got '='", "parse error message");
        check(err.errors[0].getLocation().begin.column == 6, "parse error column");
    }
}

static void testConfig()
{
    Luau::Config config;
    check(!Luau::parseConfig(R"({"languageMode": "strict"})", config), "config parsed");
    check(config.mode == Luau::Mode::Strict, "strict mode");

    std::optional<std::string> error = Luau::parseConfig(R"({"languageMode": "lenient"})", config);
    check(error == std::string("Bad mode \"lenient\".  Valid options are nocheck, nonstrict, and strict"), "bad mode rejected");
}

struct OneModule : Luau::FileResolver
{
    std::optional<Luau::SourceCode> readSource(const Luau::ModuleName& name) override
    {
        if (name != "main")
            return std::nullopt;
        return Luau::SourceCode{"--!strict\nlocal n: number = 1\nlocal s: string = n\n", Luau::SourceCode::Module};
    }
};

static void testAnalysis()
{
    OneModule files;
    Luau::NullConfigResolver configs;
    Luau::Frontend frontend(Luau::SolverMode::New, &files, &configs);
    Luau::registerBuiltinGlobals(frontend, frontend.globals);
    Luau::freeze(frontend.globals.globalTypes);

    Luau::CheckResult result = frontend.check("main");
    check(result.errors.size() == 1, "one type error");
    if (!result.errors.empty())
    {
        const Luau::TypeError& e = result.errors[0];
        printf("type error: %s at line %u\n", Luau::toString(e).c_str(), e.location.begin.line);
        check(Luau::get<Luau::TypeMismatch>(e) != nullptr, "type mismatch");
        check(Luau::toString(e) == "Expected this to be 'string', but got 'number'", "type error message");
        check(e.location.begin.line == 2, "type error line");
    }
}

int main()
{
    testVm();
    testCodeGen();
    testRequire();
    testAst();
    testConfig();
    testAnalysis();

    if (failures)
    {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    printf("ok\n");
    return 0;
}
