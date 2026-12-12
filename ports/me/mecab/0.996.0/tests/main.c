#include <mecab.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#define MKDIR(d) _mkdir(d)
#define RMDIR _rmdir
#define GETPID _getpid
#else
#include <sys/stat.h>
#include <unistd.h>
#define MKDIR(d) mkdir(d, 0755)
#define RMDIR rmdir
#define GETPID getpid
#endif

#define CHECK(c)                                                          \
  do {                                                                    \
    if (!(c)) {                                                           \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      return 1;                                                           \
    }                                                                     \
  } while (0)

/* A dictionary written for this test.  Context id 0 is BOS/EOS, 1 a noun and
   2 a particle; matrix.def makes noun-noun and particle-particle transitions
   cost more, so the best path alternates. */
static const char *const kSources[][2] = {
    {"dicrc", "cost-factor = 800\nbos-feature = BOS/EOS,*,*,*\n"},
    {"char.def",
     "DEFAULT 0 1 0\nSPACE 0 1 0\nKATAKANA 1 1 0\n0x0020 SPACE\n"
     "0x30A1..0x30FF KATAKANA\n"},
    {"unk.def",
     "DEFAULT,1,1,5000,記号,未知語,*\nSPACE,1,1,5000,空白,*,*\n"
     "KATAKANA,1,1,3000,名詞,未知語,*\n"},
    {"matrix.def",
     "3 3\n0 0 0\n0 1 0\n0 2 2000\n1 0 0\n1 1 1000\n1 2 0\n2 0 1000\n"
     "2 1 0\n2 2 2000\n"},
    {"lex.csv",
     "すもも,1,1,1000,名詞,一般,すもも\nもも,1,1,1000,名詞,一般,もも\n"
     "も,2,2,1000,助詞,係助詞,も\nの,2,2,1000,助詞,連体化,の\n"
     "うち,1,1,1000,名詞,非自立,うち\n"},
};

static const char *const kOutputs[] = {"char.bin", "matrix.bin", "sys.dic",
                                       "unk.dic"};

static const char kSentence[] = "すもももももももものうち";
static const char kBest[] =
    "すもも\t名詞,一般,すもも\nも\t助詞,係助詞,も\nもも\t名詞,一般,もも\n"
    "も\t助詞,係助詞,も\nもも\t名詞,一般,もも\nの\t助詞,連体化,の\n"
    "うち\t名詞,非自立,うち\nEOS\n";
static const char kSecond[] =
    "すもも\t名詞,一般,すもも\nもも\t名詞,一般,もも\nもも\t名詞,一般,もも\n"
    "もも\t名詞,一般,もも\nの\t助詞,連体化,の\nうち\t名詞,非自立,うち\nEOS\n";
static const char kUnknown[] =
    "テスト\t名詞,未知語,*\nの\t助詞,連体化,の\nうち\t名詞,非自立,うち\nEOS\n";

static int write_file(const char *path, const char *text) {
  FILE *f = fopen(path, "wb");
  if (f == NULL) return 0;
  if (fputs(text, f) < 0) {
    fclose(f);
    return 0;
  }
  return fclose(f) == 0;
}

/* Writes the dictionary sources into dir and compiles them. */
static int build(const char *dir) {
  char path[600];
  char a0[] = "mecab-dict-index", a1[] = "-d", a3[] = "-o", a5[] = "-f",
       a6[] = "UTF-8", a7[] = "-t", a8[] = "UTF-8";
  char d[512];
  char *argv[9];
  size_t i;

  if (MKDIR(dir) != 0) return 0;
  for (i = 0; i < sizeof kSources / sizeof kSources[0]; ++i) {
    sprintf(path, "%s/%s", dir, kSources[i][0]);
    if (!write_file(path, kSources[i][1])) return 0;
  }
  strcpy(d, dir);
  argv[0] = a0;
  argv[1] = a1;
  argv[2] = d;
  argv[3] = a3;
  argv[4] = d;
  argv[5] = a5;
  argv[6] = a6;
  argv[7] = a7;
  argv[8] = a8;
  return mecab_dict_index(9, argv) == 0;
}

static void clean(const char *dir) {
  char path[600];
  size_t i;
  for (i = 0; i < sizeof kSources / sizeof kSources[0]; ++i) {
    sprintf(path, "%s/%s", dir, kSources[i][0]);
    remove(path);
  }
  for (i = 0; i < sizeof kOutputs / sizeof kOutputs[0]; ++i) {
    sprintf(path, "%s/%s", dir, kOutputs[i]);
    remove(path);
  }
  RMDIR(dir);
}

int main(void) {
  static const char *const surfaces[] = {"すもも", "も", "もも", "も",
                                         "もも",   "の", "うち"};
  const char *tmp = getenv("TMPDIR");
  char base[512], dir[600], rc[600], missing[600];
  char a0[] = "mecab", a1[] = "-r", a3[] = "-d";
  char *argv[5];
  mecab_t *mecab;
  mecab_model_t *model;
  mecab_lattice_t *lattice;
  const mecab_dictionary_info_t *info;
  const mecab_node_t *node;
  char expected[1024];
  size_t i;

  if (tmp == NULL || *tmp == '\0') tmp = getenv("TEMP");
  if (tmp == NULL || *tmp == '\0') tmp = "/tmp";
  CHECK(strlen(tmp) < 400);
  sprintf(base, "%s/mecab-c-%ld", tmp, (long)GETPID());
  sprintf(dir, "%s-dic", base);
  /* An empty resource file, so that no installed mecabrc is read. */
  sprintf(rc, "%s-rc", base);
  CHECK(write_file(rc, ""));
  sprintf(missing, "%s-missing", base);

  CHECK(strcmp(mecab_version(), "0.996") == 0);
  CHECK(build(dir));

  argv[0] = a0;
  argv[1] = a1;
  argv[2] = rc;
  argv[3] = a3;
  argv[4] = dir;
  mecab = mecab_new(5, argv);
  CHECK(mecab != NULL);
  info = mecab_dictionary_info(mecab);
  CHECK(info != NULL && info->type == MECAB_SYS_DIC);
  CHECK(strcmp(info->charset, "UTF-8") == 0);
  CHECK(info->size == 5 && info->lsize == 3 && info->rsize == 3);
  CHECK(info->version == 102 && info->next == NULL);

  CHECK(strcmp(mecab_sparse_tostr(mecab, kSentence), kBest) == 0);
  node = mecab_sparse_tonode(mecab, kSentence);
  CHECK(node != NULL && node->stat == MECAB_BOS_NODE);
  CHECK(strcmp(node->feature, "BOS/EOS,*,*,*") == 0);
  for (i = 0; i < 7; ++i) {
    node = node->next;
    CHECK(node->stat == MECAB_NOR_NODE);
    CHECK(node->length == strlen(surfaces[i]));
    CHECK(memcmp(node->surface, surfaces[i], node->length) == 0);
    CHECK(node->lcAttr == (i % 2 == 0 ? 1 : 2));
  }
  node = node->next;
  CHECK(node->stat == MECAB_EOS_NODE && node->next == NULL);
  CHECK(node->cost == 7000);

  strcpy(expected, kBest);
  strcat(expected, kSecond);
  CHECK(strcmp(mecab_nbest_sparse_tostr(mecab, 2, kSentence), expected) == 0);
  CHECK(strcmp(mecab_sparse_tostr(mecab, "テストのうち"), kUnknown) == 0);
  mecab_destroy(mecab);

  model = mecab_model_new(5, argv);
  CHECK(model != NULL);
  CHECK(mecab_model_transition_cost(model, 1, 1) == 1000);
  CHECK(mecab_model_transition_cost(model, 0, 2) == 2000);
  CHECK(mecab_model_transition_cost(model, 2, 0) == 1000);
  mecab = mecab_model_new_tagger(model);
  lattice = mecab_model_new_lattice(model);
  CHECK(mecab != NULL && lattice != NULL);
  mecab_lattice_set_request_type(lattice, MECAB_NBEST);
  mecab_lattice_set_sentence(lattice, kSentence);
  CHECK(mecab_parse_lattice(mecab, lattice));
  CHECK(strcmp(mecab_lattice_tostr(lattice), kBest) == 0);
  /* The first next() yields the best path again. */
  CHECK(mecab_lattice_next(lattice));
  CHECK(strcmp(mecab_lattice_tostr(lattice), kBest) == 0);
  CHECK(mecab_lattice_next(lattice));
  CHECK(strcmp(mecab_lattice_tostr(lattice), kSecond) == 0);
  mecab_lattice_destroy(lattice);
  mecab_destroy(mecab);
  mecab_model_destroy(model);

  argv[4] = missing;
  CHECK(mecab_new(5, argv) == NULL);
  /* mecab_new() replaces the failed model's message with its own empty one
     (tagger.cpp:1052), so the message is read after mecab_model_new(). */
  CHECK(mecab_model_new(5, argv) == NULL);
#ifdef _WIN32
  /* libmecab.cpp keeps the message in a TLS slot that its DllMain
     allocates, which a static library's consumer never runs. */
  CHECK(strcmp(mecab_strerror(NULL), "Unknown Error") == 0);
#else
  CHECK(strstr(mecab_strerror(NULL), "no such file or directory") != NULL);
#endif

  clean(dir);
  remove(rc);
  puts("ok");
  return 0;
}
