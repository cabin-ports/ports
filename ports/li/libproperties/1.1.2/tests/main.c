/* Consumer test: parsing properties text from memory, whole and in tiny
   chunks, comments, separators, continuation lines, escapes, and stopping
   from the handler. */
#include <properties.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, const char *what, int line)
{
  if (!ok) {
    fprintf(stderr, "main.c:%d: check failed: %s\n", line, what);
    ++failures;
  }
}
#define CHECK(cond) check((cond) ? 1 : 0, #cond, __LINE__)

struct pair {
  char key[32];
  char val[32];
  int key_len;
  int val_len;
};

struct record {
  struct pair pairs[8];
  int count;
  int stop_after;
};

static int on_pair(void *context, char *key, int key_len, char *val,
                   int val_len)
{
  struct record *rec = (struct record *)context;
  /* Keeps the last eight pairs. */
  struct pair *p = &rec->pairs[rec->count % 8];
  strcpy(p->key, key);
  strcpy(p->val, val);
  p->key_len = key_len;
  p->val_len = val_len;
  ++rec->count;
  return rec->stop_after != 0 && rec->count >= rec->stop_after;
}

static void check_pair(const struct record *rec, int i, const char *key,
                       const char *val)
{
  const struct pair *p = &rec->pairs[i];
  CHECK(strcmp(p->key, key) == 0);
  CHECK(strcmp(p->val, val) == 0);
  CHECK(p->key_len == (int)strlen(key));
  CHECK(p->val_len == (int)strlen(val));
}

static int parse(const char *text, struct record *rec)
{
  struct properties_source_string_t src;
  memset(rec, 0, sizeof *rec);
  src.str = (char *)text;
  src.end = (char *)text + strlen(text);
  return properties_parse(&src, properties_source_string_read, rec, on_pair);
}

/* Source that delivers at most three bytes per call. */
static int trickle(void *source, char *buf, int *size)
{
  if (*size > 3) *size = 3;
  return properties_source_string_read(source, buf, size);
}

int main(void)
{
  static const char text[] =
    "# comment\n"
    "! another comment\n"
    "\n"
    "key1 = value1\n"
    "key2:value two\n"
    "  indented\t=  spaced out\n"
    "key3 = multi\\\n"
    "    line\n"
    "key\\ 4=a\\tb\\nc\\\\d\n"
    "last=end";
  struct record rec;
  struct properties_source_string_t src;
  char big[8192];
  int i, n = 0;

  CHECK(parse(text, &rec) == 0);
  CHECK(rec.count == 6);
  check_pair(&rec, 0, "key1", "value1");
  check_pair(&rec, 1, "key2", "value two");
  check_pair(&rec, 2, "indented", "spaced out");
  check_pair(&rec, 3, "key3", "multiline");
  check_pair(&rec, 4, "key 4", "a\tb\nc\\d");
  check_pair(&rec, 5, "last", "end");

  /* The same text through a source that forces many refills. */
  memset(&rec, 0, sizeof rec);
  src.str = (char *)text;
  src.end = (char *)text + strlen(text);
  CHECK(properties_parse(&src, trickle, &rec, on_pair) == 0);
  CHECK(rec.count == 6);
  check_pair(&rec, 3, "key3", "multiline");
  check_pair(&rec, 5, "last", "end");

  /* A handler returning nonzero ends the parse at once. */
  memset(&rec, 0, sizeof rec);
  rec.stop_after = 2;
  src.str = (char *)text;
  src.end = (char *)text + strlen(text);
  properties_parse(&src, properties_source_string_read, &rec, on_pair);
  CHECK(rec.count == 2);
  check_pair(&rec, 1, "key2", "value two");

  /* Input larger than the parser's internal cache. */
  for (i = 0; i < 600; ++i) n += sprintf(big + n, "k%d=v%d\n", i, i);
  CHECK(parse(big, &rec) == 0);
  CHECK(rec.count == 600);
  check_pair(&rec, 599 % 8, "k599", "v599");

  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  puts("libproperties C consumer: OK");
  return 0;
}
