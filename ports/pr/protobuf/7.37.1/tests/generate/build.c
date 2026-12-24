/* Has the protoc of this package's [build-dependencies] compile
 * schema/library.proto into C++ and, through the three plugins, into C for
 * upb.  Cabin gives the script the path of each program in CABIN_BIN_<NAME>. */

/* Declares `fork`, `execv`, and `waitpid` under `-std=c11`. */
#define _POSIX_C_SOURCE 200809L
/* Quiets MSVC's advice to use its own `_s` functions. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

static char *arguments[16];
static int count;

/* Adds <option><value> to protoc's arguments. */
static void add(const char *option, const char *value) {
    char *argument = malloc(strlen(option) + strlen(value) + 1);
    if (!argument) {
        exit(1);
    }
    strcpy(argument, option);
    strcat(argument, value);
    arguments[count++] = argument;
}

/* Runs protoc and waits for it, without a shell. */
static int run(const char *protoc) {
#ifdef _WIN32
    /* CreateProcess, as Cabin's documentation of build scripts advises
     * for a program the script did not write. */
    static char command[32768];
    STARTUPINFOA startup = {sizeof startup};
    PROCESS_INFORMATION process;
    DWORD status = 1;
    size_t length = 0;
    int i;
    for (i = 0; i < count; i++) {
        length += snprintf(command + length, sizeof command - length, "\"%s\" ", arguments[i]);
        if (length >= sizeof command) {
            return -1;
        }
    }
    if (!CreateProcessA(protoc, command, NULL, NULL, TRUE, 0, NULL, NULL, &startup, &process)) {
        return -1;
    }
    WaitForSingleObject(process.hProcess, INFINITE);
    GetExitCodeProcess(process.hProcess, &status);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return (int)status;
#else
    int status = 0;
    pid_t child = fork();
    if (child == 0) {
        execv(protoc, arguments);
        _exit(127);
    }
    if (child < 0 || waitpid(child, &status, 0) != child || !WIFEXITED(status)) {
        return -1;
    }
    return WEXITSTATUS(status);
#endif
}

int main(void) {
    const char *out = getenv("CABIN_OUT_DIR");
    const char *root = getenv("CABIN_MANIFEST_DIR");
    const char *protoc = getenv("CABIN_BIN_PROTOC");
    const char *upb = getenv("CABIN_BIN_PROTOC_GEN_UPB");
    const char *minitable = getenv("CABIN_BIN_PROTOC_GEN_UPB_MINITABLE");
    const char *upbdefs = getenv("CABIN_BIN_PROTOC_GEN_UPBDEFS");
    FILE *result;

    /* Windows and protoc would look for a program without a path on PATH. */
    if (!protoc || !upb || !minitable || !upbdefs) {
        fputs("a build dependency's program is missing\n", stderr);
        return 1;
    }
    add("protoc", "");
    add("--cpp_out=", out);
    add("--upb_out=", out);
    add("--upb_minitable_out=", out);
    add("--upbdefs_out=", out);
    add("--plugin=protoc-gen-upb=", upb);
    add("--plugin=protoc-gen-upb_minitable=", minitable);
    add("--plugin=protoc-gen-upbdefs=", upbdefs);
    add("--proto_path=", root);
    add("schema/library.proto", "");
    if (run(protoc) != 0) {
        fputs("protoc failed\n", stderr);
        return 1;
    }

    result = fopen(getenv("CABIN_RESULT_FILE"), "w");
    if (!result) {
        return 1;
    }
    fprintf(result, "include-dir generate %s\n", out);
    fprintf(result, "source generate %s/schema/library.pb.cc\n", out);
    fprintf(result, "include-dir generate-upb %s\n", out);
    fprintf(result, "source generate-upb %s/schema/library.upb_minitable.c\n", out);
    fprintf(result, "source generate-upb %s/schema/library.upbdefs.c\n", out);
    fprintf(result, "rerun-if-changed %s/schema\n", root);
    return fclose(result) != 0;
}
