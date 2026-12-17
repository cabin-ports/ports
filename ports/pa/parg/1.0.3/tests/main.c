#include <string.h>

#include <parg.h>

int main(void) {
  char *args[] = {"tool", "-vn42", "-x", NULL};
  char *output[] = {"tool", "--output=result", NULL};
  const struct parg_option options[] = {
      {"output", PARG_REQARG, NULL, 'o'},
      {NULL, 0, NULL, 0},
  };
  struct parg_state state;

  parg_init(&state);
  if (parg_getopt(&state, 3, args, "vn:") != 'v' || state.optarg != NULL)
    return 1;
  if (parg_getopt(&state, 3, args, "vn:") != 'n' ||
      !state.optarg || strcmp(state.optarg, "42") != 0)
    return 2;
  if (parg_getopt(&state, 3, args, "vn:") != '?' || state.optopt != 'x')
    return 3;
  if (parg_getopt(&state, 3, args, "vn:") != -1)
    return 4;

  parg_init(&state);
  if (parg_getopt_long(&state, 2, output, "", options, NULL) != 'o' ||
      !state.optarg || strcmp(state.optarg, "result") != 0)
    return 5;
  return 0;
}
