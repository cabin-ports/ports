/* C consumer: a world loads a bundle the test writes to a temporary directory
 * and reports its plugin's URI, name and ports. */
#ifndef _WIN32
#  define _POSIX_C_SOURCE 200809L
#endif

#include <lilv/lilv.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#  include <direct.h>
#  include <process.h>
#  define SEP "\\"
#  define make_dir(path) _mkdir(path)
#  define remove_dir(path) _rmdir(path)
#  define process_id() _getpid()
#else
#  include <sys/stat.h>
#  include <unistd.h>
#  define SEP "/"
#  define make_dir(path) mkdir(path, 0700)
#  define remove_dir(path) rmdir(path)
#  define process_id() getpid()
#endif

#define PLUGIN_URI "http://example.org/lilv-cabin-test"

static int failures = 0;

static void check(int ok, const char* what, int line) {
  if (!ok) {
    fprintf(stderr, "main.c:%d: check failed: %s\n", line, what);
    ++failures;
  }
}
#define CHECK(cond) check((cond), #cond, __LINE__)

static int write_file(const char* path, const char* text) {
  FILE* f = fopen(path, "wb");
  if (!f) return 0;
  const int ok = fputs(text, f) >= 0;
  return fclose(f) == 0 && ok;
}

int main(void) {
  const char* tmp = getenv("TMPDIR");
  if (!tmp) tmp = getenv("TEMP");
  if (!tmp) tmp = getenv("TMP");
  if (!tmp) tmp = "/tmp";

  char dir[1024];
  char manifest[1100];
  char plugin[1100];
  snprintf(dir, sizeof(dir), "%s" SEP "lilv-cabin-test-%d.lv2", tmp, (int)process_id());
  snprintf(manifest, sizeof(manifest), "%s" SEP "manifest.ttl", dir);
  snprintf(plugin, sizeof(plugin), "%s" SEP "plugin.ttl", dir);

  if (make_dir(dir) != 0) {
    fprintf(stderr, "cannot create %s\n", dir);
    return 1;
  }
  const int wrote =
      write_file(manifest,
                 "@prefix lv2: <http://lv2plug.in/ns/lv2core#> .\n"
                 "@prefix rdfs: <http://www.w3.org/2000/01/rdf-schema#> .\n"
                 "<" PLUGIN_URI "> a lv2:Plugin ;\n"
                 "  lv2:binary <test.so> ;\n"
                 "  rdfs:seeAlso <plugin.ttl> .\n") &&
      write_file(plugin,
                 "@prefix doap: <http://usefulinc.com/ns/doap#> .\n"
                 "@prefix lv2: <http://lv2plug.in/ns/lv2core#> .\n"
                 "<" PLUGIN_URI "> a lv2:Plugin ;\n"
                 "  doap:name \"Cabin Test Plugin\" ;\n"
                 "  lv2:port [\n"
                 "    a lv2:InputPort, lv2:ControlPort ;\n"
                 "    lv2:index 0 ; lv2:symbol \"gain\" ; lv2:name \"Gain\"\n"
                 "  ] , [\n"
                 "    a lv2:OutputPort, lv2:ControlPort ;\n"
                 "    lv2:index 1 ; lv2:symbol \"level\" ; lv2:name \"Level\"\n"
                 "  ] .\n");
  CHECK(wrote);

  LilvWorld* world = lilv_world_new();
  CHECK(world != NULL);
  if (world && wrote) {
    char bundle[1100];
    snprintf(bundle, sizeof(bundle), "%s" SEP, dir);
    LilvNode* bundle_uri = lilv_new_file_uri(world, NULL, bundle);
    lilv_world_load_bundle(world, bundle_uri);
    lilv_node_free(bundle_uri);

    LilvNode* uri = lilv_new_uri(world, PLUGIN_URI);
    CHECK(lilv_node_is_uri(uri));
    CHECK(strcmp(lilv_node_as_uri(uri), PLUGIN_URI) == 0);
    CHECK(lilv_plugins_size(lilv_world_get_all_plugins(world)) == 1);

    const LilvPlugin* p = lilv_plugins_get_by_uri(lilv_world_get_all_plugins(world), uri);
    CHECK(p != NULL);
    if (p) {
      CHECK(strcmp(lilv_node_as_uri(lilv_plugin_get_uri(p)), PLUGIN_URI) == 0);
      LilvNode* name = lilv_plugin_get_name(p);
      CHECK(name != NULL && strcmp(lilv_node_as_string(name), "Cabin Test Plugin") == 0);
      lilv_node_free(name);
      CHECK(lilv_plugin_get_num_ports(p) == 2);

      LilvNode* gain = lilv_new_string(world, "gain");
      const LilvPort* port = lilv_plugin_get_port_by_symbol(p, gain);
      CHECK(port != NULL && lilv_port_get_index(p, port) == 0);
      lilv_node_free(gain);
      const LilvPort* level = lilv_plugin_get_port_by_index(p, 1);
      CHECK(level != NULL && strcmp(lilv_node_as_string(lilv_port_get_symbol(p, level)), "level") == 0);
    }
    lilv_node_free(uri);
  }
  lilv_world_free(world);

  remove(manifest);
  remove(plugin);
  remove_dir(dir);

  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  puts("lilv C consumer test passed");
  return 0;
}
