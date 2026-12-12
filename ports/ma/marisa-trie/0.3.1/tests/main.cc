#include <marisa.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

namespace {
int failures = 0;

void check(bool ok, const char *what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}

bool lookup(const marisa::Trie &trie, const char *key, std::size_t *id) {
  marisa::Agent agent;
  agent.set_query(key);
  if (!trie.lookup(agent)) return false;
  *id = agent.key().id();
  return true;
}

std::string reverse(const marisa::Trie &trie, std::size_t id) {
  marisa::Agent agent;
  agent.set_query(id);
  trie.reverse_lookup(agent);
  return std::string(agent.key().str());
}

std::vector<std::string> prefixes_of(const marisa::Trie &trie, const char *q) {
  std::vector<std::string> out;
  marisa::Agent agent;
  agent.set_query(q);
  while (trie.common_prefix_search(agent)) out.emplace_back(agent.key().str());
  return out;
}

std::vector<std::string> completions_of(const marisa::Trie &trie,
                                        const char *q) {
  std::vector<std::string> out;
  marisa::Agent agent;
  agent.set_query(q);
  while (trie.predictive_search(agent)) out.emplace_back(agent.key().str());
  std::sort(out.begin(), out.end());
  return out;
}

void check_trie(const marisa::Trie &trie, const char *when) {
  std::printf("-- %s\n", when);
  check(trie.num_keys() == 9, "num_keys");

  // Every key maps to a distinct id in [0, 9) and back.
  const char *keys[] = {"a",    "app",  "apple", "application", "apply",
                        "ban",  "band", "bank",  "banana"};
  std::vector<bool> seen(9, false);
  for (const char *k : keys) {
    std::size_t id = 99;
    check(lookup(trie, k, &id), "lookup finds key");
    check(id < 9 && !seen[id], "lookup id is unique and in range");
    if (id < 9) seen[id] = true;
    if (id < 9) check(reverse(trie, id) == k, "reverse_lookup returns the key");
  }
  std::size_t id = 0;
  check(!lookup(trie, "appl", &id), "lookup rejects a proper prefix");
  check(!lookup(trie, "bananas", &id), "lookup rejects an extension");
  check(!lookup(trie, "", &id), "lookup rejects the empty string");

  check(prefixes_of(trie, "applications") ==
            (std::vector<std::string>{"a", "app", "application"}),
        "common_prefix_search applications");
  check(prefixes_of(trie, "banana") ==
            (std::vector<std::string>{"ban", "banana"}),
        "common_prefix_search banana");
  check(prefixes_of(trie, "zebra").empty(), "common_prefix_search no match");

  check(completions_of(trie, "app") ==
            (std::vector<std::string>{"app", "apple", "application", "apply"}),
        "predictive_search app");
  check(completions_of(trie, "ban") ==
            (std::vector<std::string>{"ban", "banana", "band", "bank"}),
        "predictive_search ban");
  check(completions_of(trie, "c").empty(), "predictive_search no match");
}
}  // namespace

int main() {
  marisa::Keyset keyset;
  for (const char *k : {"banana", "apply", "a", "application", "bank", "ban",
                        "app", "band", "apple"})
    keyset.push_back(k);
  check(keyset.size() == 9, "keyset size");

  marisa::Trie trie;
  trie.build(keyset);
  check_trie(trie, "built");

  // Round trip through a stream, as the iostream operators serialize it.
  std::stringstream stream;
  stream << trie;
  marisa::Trie from_stream;
  stream >> from_stream;
  check_trie(from_stream, "stream round trip");

  // Round trip through a file, read and memory-mapped.
  const std::string path =
      (std::filesystem::temp_directory_path() / "cabin-marisa-trie.dic")
          .string();
  trie.save(path.c_str());
  {
    marisa::Trie loaded;
    loaded.load(path.c_str());
    check_trie(loaded, "file load");
    marisa::Trie mapped;
    mapped.mmap(path.c_str());
    check_trie(mapped, "file mmap");
  }
  std::filesystem::remove(path);

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
