// C++ consumer: the lilvmm.hpp wrappers load a bundle the test writes to a
// temporary directory and report its plugin's URI, name and ports.
#include <lilv/lilvmm.hpp>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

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

namespace {

int failures = 0;

void check(bool ok, int line, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(expr) check((expr), __LINE__, #expr)

bool write_file(const std::string& path, const char* text) {
  std::FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return false;
  const bool ok = std::fputs(text, f) >= 0;
  return std::fclose(f) == 0 && ok;
}

}  // namespace

int main() {
  const char* tmp = std::getenv("TMPDIR");
  if (!tmp) tmp = std::getenv("TEMP");
  if (!tmp) tmp = std::getenv("TMP");
  if (!tmp) tmp = "/tmp";

  const std::string dir =
      std::string(tmp) + SEP "lilv-cabin-test-cxx-" + std::to_string(process_id()) + ".lv2";
  const std::string manifest = dir + SEP "manifest.ttl";
  const std::string plugin = dir + SEP "plugin.ttl";

  if (make_dir(dir.c_str()) != 0) {
    std::fprintf(stderr, "cannot create %s\n", dir.c_str());
    return 1;
  }
  const bool wrote =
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

  if (wrote) {
    Lilv::World world;
    LilvNode* bundle_uri = lilv_new_file_uri(world.me, nullptr, (dir + SEP).c_str());
    world.load_bundle(bundle_uri);
    lilv_node_free(bundle_uri);

    Lilv::Plugins plugins = world.get_all_plugins();
    CHECK(plugins.size() == 1);

    LilvNode* uri = world.new_uri(PLUGIN_URI);
    Lilv::Plugin p = plugins.get_by_uri(uri);
    lilv_node_free(uri);
    CHECK(p.me != nullptr);
    if (p.me) {
      CHECK(p.verify());
      CHECK(std::strcmp(p.get_uri().as_uri(), PLUGIN_URI) == 0);
      CHECK(std::strcmp(p.get_name().as_string(), "Cabin Test Plugin") == 0);
      CHECK(p.get_num_ports() == 2);

      LilvNode* gain = world.new_string("gain");
      Lilv::Port port = p.get_port_by_symbol(gain);
      lilv_node_free(gain);
      CHECK(port.me != nullptr && lilv_port_get_index(p.me, port.me) == 0);
      Lilv::Port level = p.get_port_by_index(1);
      CHECK(level.me != nullptr &&
            std::strcmp(lilv_node_as_string(level.get_symbol()), "level") == 0);
    }
  }

  std::remove(manifest.c_str());
  std::remove(plugin.c_str());
  remove_dir(dir.c_str());

  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("lilv C++ consumer test passed");
  return 0;
}
