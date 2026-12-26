#include <INIReader.h>
#include <ini.h>

#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

struct State {
  int count;
  int name_ok;
  int port;
};

static int handler(void* user, const char* section, const char* name, const char* value) {
  State* s = static_cast<State*>(user);
  s->count++;
  if (!std::strcmp(section, "server") && !std::strcmp(name, "name")) s->name_ok = !std::strcmp(value, "cabin");
  if (!std::strcmp(section, "server") && !std::strcmp(name, "port")) s->port = std::atoi(value);
  return 1;
}

int main() {
  State s = {0, 0, 0};
  const char* text = "; comment\n[server]\nname = cabin\nport=8080\n[other]\nx = y\n";
  if (ini_parse_string(text, handler, &s) != 0) return 1;
  if (s.count != 3) return 2;
  if (!s.name_ok) return 3;
  if (s.port != 8080) return 4;
  // A line without '=' is reported as an error at its line number.
  if (ini_parse_string("[a]\nbroken\n", handler, &s) != 2) return 5;

  // The C++ interface.
  const std::string config =
      "[user]\nname = Cabin\nlines = first\n  second\nactive = yes\npi = 3.25\nbig = 1000000000000\n";
  const INIReader reader(config.data(), config.size());
  if (reader.ParseError() != 0) return 6;
  if (reader.GetString("user", "NAME", "") != "Cabin") return 7;
  if (reader.Get("user", "lines", "") != "first\nsecond") return 8;
  if (!reader.GetBoolean("user", "active", false) || reader.GetReal("user", "pi", 0) != 3.25) return 9;
  if (reader.GetInteger64("user", "big", 0) != 1000000000000 || reader.GetInteger("user", "none", -1) != -1)
    return 10;
  if (reader.Sections() != std::vector<std::string>{"user"} || reader.HasValue("user", "none")) return 11;
  if (INIReader("no-such-file.ini").ParseError() != -1) return 12;
  return 0;
}
