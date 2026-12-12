#include <mecab.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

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
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, \
                   #c);                                                   \
      return 1;                                                           \
    }                                                                     \
  } while (0)

namespace {

// A dictionary written for this test.  Context id 0 is BOS/EOS, 1 a noun and
// 2 a particle; matrix.def makes noun-noun and particle-particle transitions
// cost more, so the best path alternates.
const char *const kSources[][2] = {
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

const char *const kOutputs[] = {"char.bin", "matrix.bin", "sys.dic",
                                "unk.dic"};

const char kSentence[] = "すもももももももものうち";
const char kBest[] =
    "すもも\t名詞,一般,すもも\nも\t助詞,係助詞,も\nもも\t名詞,一般,もも\n"
    "も\t助詞,係助詞,も\nもも\t名詞,一般,もも\nの\t助詞,連体化,の\n"
    "うち\t名詞,非自立,うち\nEOS\n";
const char kSecond[] =
    "すもも\t名詞,一般,すもも\nもも\t名詞,一般,もも\nもも\t名詞,一般,もも\n"
    "もも\t名詞,一般,もも\nの\t助詞,連体化,の\nうち\t名詞,非自立,うち\nEOS\n";
const char kUnknown[] =
    "テスト\t名詞,未知語,*\nの\t助詞,連体化,の\nうち\t名詞,非自立,うち\nEOS\n";
// "テストのうち" and kUnknown in Shift_JIS.
const char kSjisSentence[] = "\203e\203X\203g\202\314\202\244\202\277";
const char kSjisUnknown[] =
    "\203e\203X\203g\t\226\274\216\214,\226\242\222m\214\352,*\n"
    "\202\314\t\217\225\216\214,\230A\221\314\211\273,\202\314\n"
    "\202\244\202\277\t\226\274\216\214,\224\361\216\251\227\247,"
    "\202\244\202\277\nEOS\n";

struct Args {
  explicit Args(const std::vector<std::string> &args) : strings(args) {
    for (size_t i = 0; i < strings.size(); ++i) {
      pointers.push_back(&strings[i][0]);
    }
  }
  int argc() const { return static_cast<int>(pointers.size()); }
  char **argv() { return &pointers[0]; }
  std::vector<std::string> strings;
  std::vector<char *> pointers;
};

std::string join(const std::string &dir, const char *file) {
  return dir + "/" + file;
}

// Writes the dictionary sources into dir and compiles them to charset.
bool build(const std::string &dir, const char *charset) {
  if (MKDIR(dir.c_str()) != 0) {
    return false;
  }
  for (size_t i = 0; i < sizeof(kSources) / sizeof(kSources[0]); ++i) {
    std::FILE *f = std::fopen(join(dir, kSources[i][0]).c_str(), "wb");
    if (!f || std::fputs(kSources[i][1], f) < 0 || std::fclose(f) != 0) {
      return false;
    }
  }
  std::vector<std::string> args;
  args.push_back("mecab-dict-index");
  args.push_back("-d");
  args.push_back(dir);
  args.push_back("-o");
  args.push_back(dir);
  args.push_back("-f");
  args.push_back("UTF-8");
  args.push_back("-t");
  args.push_back(charset);
  Args a(args);
  return mecab_dict_index(a.argc(), a.argv()) == 0;
}

MeCab::Model *open_model(const std::string &rc, const std::string &dir) {
  std::vector<std::string> args;
  args.push_back("mecab");
  args.push_back("-r");
  args.push_back(rc);
  args.push_back("-d");
  args.push_back(dir);
  Args a(args);
  return MeCab::createModel(a.argc(), a.argv());
}

void clean(const std::string &dir) {
  for (size_t i = 0; i < sizeof(kSources) / sizeof(kSources[0]); ++i) {
    std::remove(join(dir, kSources[i][0]).c_str());
  }
  for (size_t i = 0; i < sizeof(kOutputs) / sizeof(kOutputs[0]); ++i) {
    std::remove(join(dir, kOutputs[i]).c_str());
  }
  RMDIR(dir.c_str());
}

}  // namespace

int main() {
  const char *tmp = std::getenv("TMPDIR");
  if (tmp == NULL || *tmp == '\0') tmp = std::getenv("TEMP");
  if (tmp == NULL || *tmp == '\0') tmp = "/tmp";
  char pid[32];
  std::sprintf(pid, "%ld", static_cast<long>(GETPID()));
  const std::string base = std::string(tmp) + "/mecab-cc-" + pid;
  const std::string utf8 = base + "-utf8";
  const std::string sjis = base + "-sjis";
  // An empty resource file, so that no installed mecabrc is read.
  const std::string rc = base + "-rc";
  std::FILE *f = std::fopen(rc.c_str(), "wb");
  CHECK(f && std::fclose(f) == 0);

  CHECK(std::strcmp(MeCab::Tagger::version(), "0.996") == 0);
  CHECK(build(utf8, "UTF-8"));
  CHECK(build(sjis, "SHIFT-JIS"));

  MeCab::Model *model = open_model(rc, utf8);
  CHECK(model != NULL);
  const MeCab::DictionaryInfo *info = model->dictionary_info();
  CHECK(info != NULL && info->type == MECAB_SYS_DIC);
  CHECK(std::strcmp(info->charset, "UTF-8") == 0);
  CHECK(info->size == 5 && info->lsize == 3 && info->rsize == 3);
  CHECK(info->version == 102 && info->next == NULL);

  MeCab::Tagger *tagger = model->createTagger();
  MeCab::Lattice *lattice = model->createLattice();
  CHECK(tagger != NULL && lattice != NULL);

  lattice->set_sentence(kSentence);
  CHECK(tagger->parse(lattice));
  CHECK(std::strcmp(lattice->toString(), kBest) == 0);
  const MeCab::Node *node = lattice->bos_node();
  CHECK(node->stat == MECAB_BOS_NODE);
  CHECK(std::strcmp(node->feature, "BOS/EOS,*,*,*") == 0);
  const char *const surfaces[] = {"すもも", "も", "もも", "も",
                                  "もも",   "の", "うち"};
  for (size_t i = 0; i < 7; ++i) {
    node = node->next;
    CHECK(node->stat == MECAB_NOR_NODE);
    CHECK(std::string(node->surface, node->length) == surfaces[i]);
    CHECK(node->lcAttr == (i % 2 == 0 ? 1 : 2));
  }
  node = node->next;
  CHECK(node->stat == MECAB_EOS_NODE && node->next == NULL);
  CHECK(node->cost == 7000);

  lattice->set_request_type(MECAB_NBEST);
  lattice->set_sentence(kSentence);
  CHECK(tagger->parse(lattice));
  CHECK(std::strcmp(lattice->toString(), kBest) == 0);
  // The first next() yields the best path again.
  CHECK(lattice->next());
  CHECK(std::strcmp(lattice->toString(), kBest) == 0);
  CHECK(lattice->next());
  CHECK(std::strcmp(lattice->toString(), kSecond) == 0);
  CHECK(std::string(tagger->parseNBest(2, kSentence)) ==
        std::string(kBest) + kSecond);

  lattice->set_request_type(MECAB_ONE_BEST);
  lattice->set_sentence("テストのうち");
  CHECK(tagger->parse(lattice));
  CHECK(std::strcmp(lattice->toString(), kUnknown) == 0);
  CHECK(lattice->bos_node()->next->stat == MECAB_UNK_NODE);

  // Shift_JIS output goes through iconv, or the Windows code page API.
  MeCab::Model *sjis_model = open_model(rc, sjis);
  CHECK(sjis_model != NULL);
  // swap() takes ownership of sjis_model; the tagger follows the swap.
  CHECK(model->swap(sjis_model));
  CHECK(std::strcmp(model->dictionary_info()->charset, "SHIFT-JIS") == 0);
  CHECK(std::strcmp(tagger->parse(kSjisSentence), kSjisUnknown) == 0);

  CHECK(open_model(rc, base) == NULL);
#ifdef _WIN32
  // libmecab.cpp keeps the message in a TLS slot that its DllMain
  // allocates, which a static library's consumer never runs.
  CHECK(std::strcmp(MeCab::getLastError(), "Unknown Error") == 0);
#else
  CHECK(std::strstr(MeCab::getLastError(), "no such file or directory") !=
        NULL);
#endif

  MeCab::deleteLattice(lattice);
  MeCab::deleteTagger(tagger);
  MeCab::deleteModel(model);
  clean(utf8);
  clean(sjis);
  std::remove(rc.c_str());
  std::puts("ok");
  return 0;
}
