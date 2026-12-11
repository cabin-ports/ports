#include <ini.h>

#include <cstdlib>
#include <cstring>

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
  return 0;
}
