#include <csv.h>

#include <cstdio>
#include <cstring>

#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                  \
    }                                                            \
  } while (0)

struct state {
  char fields[8][16];
  size_t lens[8];
  int nfields;
  int rows;
  int terms[4];
};

static void on_field(void *s, size_t len, void *data) {
  struct state *st = static_cast<struct state *>(data);
  memcpy(st->fields[st->nfields], s, len);
  st->fields[st->nfields][len] = '\0';
  st->lens[st->nfields++] = len;
}

static void on_row(int c, void *data) {
  struct state *st = static_cast<struct state *>(data);
  st->terms[st->rows++] = c;
}

int main(void) {
  struct csv_parser p;
  struct state st;
  const char *in = "a,\"b,c\"\r\n1,\"x\"\"y\"\n";
  char out[16];
  struct csv_parser q;

  memset(&st, 0, sizeof st);
  CHECK(csv_init(&p, CSV_APPEND_NULL) == 0);
  CHECK(csv_parse(&p, in, strlen(in), on_field, on_row, &st) == strlen(in));
  CHECK(csv_fini(&p, on_field, on_row, &st) == 0);
  csv_free(&p);
  CHECK(st.nfields == 4);
  CHECK(strcmp(st.fields[0], "a") == 0 && st.lens[0] == 1);
  CHECK(strcmp(st.fields[1], "b,c") == 0 && st.lens[1] == 3);
  CHECK(strcmp(st.fields[2], "1") == 0 && st.lens[2] == 1);
  CHECK(strcmp(st.fields[3], "x\"y") == 0 && st.lens[3] == 3);
  CHECK(st.rows == 2 && st.terms[0] == '\r' && st.terms[1] == '\n');

  CHECK(csv_write(out, sizeof out, "a\"b", 3) == 6);
  CHECK(memcmp(out, "\"a\"\"b\"", 6) == 0);
  CHECK(csv_write(out, sizeof out, "abc", 3) == 5);
  CHECK(memcmp(out, "\"abc\"", 5) == 0);

  CHECK(csv_init(&q, CSV_STRICT) == 0);
  CHECK(csv_parse(&q, "a\"b", 3, NULL, NULL, NULL) == 1);
  CHECK(csv_error(&q) == CSV_EPARSE);
  CHECK(strcmp(csv_strerror(CSV_EPARSE),
               "error parsing data while strict checking enabled") == 0);
  csv_set_delim(&q, ';');
  CHECK(csv_get_delim(&q) == ';');
  csv_free(&q);
  return 0;
}
