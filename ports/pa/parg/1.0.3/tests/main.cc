#include <cstring>

#include <parg.h>

int main() {
  char tool[] = "tool", verbose[] = "-v", count[] = "--count", value[] = "7";
  char *args[] = {tool, verbose, count, value, count, 0};
  const parg_option options[] = {
      {"count", PARG_REQARG, 0, 'c'},
      {0, 0, 0, 0},
  };
  parg_state state;
  int index = -1;

  parg_init(&state);
  if (parg_getopt_long(&state, 5, args, ":v", options, &index) != 'v')
    return 1;
  if (parg_getopt_long(&state, 5, args, ":v", options, &index) != 'c' ||
      index != 0 || !state.optarg || std::strcmp(state.optarg, "7") != 0)
    return 2;
  if (parg_getopt_long(&state, 5, args, ":v", options, &index) != ':' ||
      state.optopt != 'c' || state.optind != 5)
    return 3;
  return 0;
}
