#include <iniparser.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c)                                                           \
  do {                                                                     \
    if (!(c)) {                                                            \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      return 1;                                                            \
    }                                                                      \
  } while (0)

/* The directory comes from the environment: the probe's working directory is
   not writable in every sandbox. */
static void make_path(char *out, size_t size, const char *name) {
  const char *dir = getenv("TMPDIR");
  if (!dir || !*dir) dir = getenv("TEMP");
  if (!dir || !*dir) dir = getenv("TMP");
  if (!dir || !*dir) dir = ".";
  if (strlen(dir) + strlen(name) + 2 > size) abort();
  strcpy(out, dir);
  strcat(out, "/");
  strcat(out, name);
}

int main(void) {
  char path[1024];
  FILE *f;
  dictionary *d;
  make_path(path, sizeof path, "cabin-iniparser-test.ini");
  f = fopen(path, "w");
  CHECK(f != NULL);
  CHECK(fputs("[Server]\n"
        "Port = 8080\n"
        "Name = \"my host\"\n"
        "Debug = yes\n"
        "Big = 9223372036854775807\n"
        "Ratio = 2.5\n"
        "\n"
        "[Paths]\n"
        "Root = /srv ; trailing comment\n",
        f) >= 0);
  CHECK(fclose(f) == 0);

  d = iniparser_load(path);
  CHECK(d != NULL);

  CHECK(iniparser_getnsec(d) == 2);
  CHECK(strcmp(iniparser_getsecname(d, 0), "server") == 0);
  CHECK(strcmp(iniparser_getsecname(d, 1), "paths") == 0);
  CHECK(iniparser_getsecnkeys(d, "server") == 5);

  CHECK(iniparser_getint(d, "server:port", -1) == 8080);
  CHECK(strcmp(iniparser_getstring(d, "server:name", "?"), "my host") == 0);
  CHECK(strcmp(iniparser_getstring(d, "paths:root", "?"), "/srv") == 0);
  CHECK(iniparser_getboolean(d, "server:debug", 0) == 1);
  CHECK(iniparser_getint64(d, "server:big", 0) == INT64_MAX);
  CHECK(iniparser_getdouble(d, "server:ratio", 0.0) == 2.5);

  CHECK(iniparser_find_entry(d, "server:missing") == 0);
  CHECK(iniparser_getint(d, "server:missing", 42) == 42);
  CHECK(strcmp(iniparser_getstring(d, "server:missing", "dflt"), "dflt") == 0);

  CHECK(iniparser_set(d, "server:port", "9090") == 0);
  CHECK(iniparser_getint(d, "server:port", -1) == 9090);

  CHECK(INIPARSER_VERSION_MAJOR == 4);
  CHECK(INIPARSER_VERSION_MINOR == 3);
  CHECK(INIPARSER_VERSION_PATCH == 2);

  iniparser_freedict(d);
  CHECK(remove(path) == 0);
  return 0;
}
