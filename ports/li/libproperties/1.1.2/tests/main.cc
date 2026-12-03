// Consumer test: the C API through the extern "C" header, with a C++
// handler and source: parsing from memory, comments, separators,
// continuation lines, escapes, and stopping from the handler.
#include <properties.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

static int failures = 0;

#define CHECK(cond)                                                        \
  do {                                                                     \
    if (!(cond)) {                                                         \
      std::fprintf(stderr, "main.cc:%d: check failed: %s\n", __LINE__,    \
                   #cond);                                                 \
      ++failures;                                                          \
    }                                                                      \
  } while (0)

typedef std::vector<std::pair<std::string, std::string> > Pairs;

struct Record {
  Pairs pairs;
  std::size_t stop_after;
  bool lengths_ok;
  Record() : stop_after(0), lengths_ok(true) {}
};

static int on_pair(void *context, char *key, int key_len, char *val,
                   int val_len)
{
  Record *rec = static_cast<Record *>(context);
  rec->lengths_ok = rec->lengths_ok &&
                    key_len == static_cast<int>(std::strlen(key)) &&
                    val_len == static_cast<int>(std::strlen(val));
  rec->pairs.push_back(std::make_pair(std::string(key), std::string(val)));
  return rec->stop_after != 0 && rec->pairs.size() >= rec->stop_after;
}

// Source that delivers at most two bytes per call.
static int trickle(void *source, char *buf, int *size)
{
  if (*size > 2) *size = 2;
  return properties_source_string_read(source, buf, size);
}

static int parse(std::string &text, Record &rec,
                 PROPERTIES_SOURCE_READ read = properties_source_string_read)
{
  properties_source_string_t src;
  src.str = &text[0];
  src.end = &text[0] + text.size();
  return properties_parse(&src, read, &rec, on_pair);
}

int main()
{
  const char *const text =
    "# comment\n"
    "! another comment\n"
    "\n"
    "alpha = 1\n"
    "beta:two words\n"
    "\tgamma  =  3\n"
    "delta = con\\\n"
    "   tinued\n"
    "e\\ psilon=x\\ty\\nz\\\\w\n"
    "zeta=6";

  {
    std::string t(text);
    Record rec;
    CHECK(parse(t, rec) == 0);
    CHECK(rec.lengths_ok);
    CHECK(rec.pairs.size() == 6);
    if (rec.pairs.size() == 6) {
      CHECK(rec.pairs[0] == std::make_pair(std::string("alpha"), std::string("1")));
      CHECK(rec.pairs[1] == std::make_pair(std::string("beta"), std::string("two words")));
      CHECK(rec.pairs[2] == std::make_pair(std::string("gamma"), std::string("3")));
      CHECK(rec.pairs[3] == std::make_pair(std::string("delta"), std::string("continued")));
      CHECK(rec.pairs[4] == std::make_pair(std::string("e psilon"), std::string("x\ty\nz\\w")));
      CHECK(rec.pairs[5] == std::make_pair(std::string("zeta"), std::string("6")));
    }
  }

  {
    std::string t(text);
    Record rec;
    CHECK(parse(t, rec, trickle) == 0);
    CHECK(rec.pairs.size() == 6);
    if (rec.pairs.size() == 6) {
      CHECK(rec.pairs[3].second == "continued");
      CHECK(rec.pairs[5].first == "zeta");
    }
  }

  {
    std::string t(text);
    Record rec;
    rec.stop_after = 3;
    parse(t, rec);
    CHECK(rec.pairs.size() == 3);
  }

  {
    std::string t;
    for (int i = 0; i < 600; ++i) {
      char line[32];
      std::sprintf(line, "k%d=v%d\n", i, i);
      t += line;
    }
    Record rec;
    CHECK(parse(t, rec) == 0);
    CHECK(rec.pairs.size() == 600);
    if (rec.pairs.size() == 600) {
      CHECK(rec.pairs[0].first == "k0");
      CHECK(rec.pairs[599] == std::make_pair(std::string("k599"), std::string("v599")));
    }
  }

  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("libproperties C++ consumer: OK");
  return 0;
}
