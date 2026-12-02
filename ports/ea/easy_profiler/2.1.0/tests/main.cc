// Checks the version API, records three nested blocks, dumps them to a .prof
// file and reads the file back into block trees.
#include <easy/profiler.h>
#include <easy/reader.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>

static int failures = 0;

#define CHECK(cond)                                                   \
  do {                                                                \
    if (!(cond)) {                                                    \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                     \
    }                                                                 \
  } while (0)

static const char* descriptor_name(const profiler::descriptors_list_t& descriptors,
                                   const profiler::BlocksTree& tree) {
  return descriptors[tree.node->id()]->name();
}

// The working directory may not be writable.
static std::string dump_path() {
#ifdef _WIN32
  const char* dir = std::getenv("TEMP");
#else
  const char* dir = std::getenv("TMPDIR");
  if (dir == nullptr || *dir == '\0')
    dir = "/tmp";
#endif
  return std::string(dir != nullptr ? dir : ".") + "/easy_profiler_probe.prof";
}

int main() {
  CHECK(profiler::versionMajor() == 2);
  CHECK(profiler::versionMinor() == 1);
  CHECK(profiler::versionPatch() == 0);
  CHECK(profiler::version() == 0x02010000u);
  CHECK(std::strcmp(profiler::versionName(), "v2.1.0") == 0);

  // Windows event tracing needs elevation, and the Unix one reads a
  // context-switch log that the dump would add to the blocks.
  profiler::setEventTracingEnabled(false);
  CHECK(!profiler::isEventTracingEnabled());

  EASY_PROFILER_ENABLE;
  CHECK(profiler::isEnabled());
  {
    EASY_BLOCK("outer");
    {
      EASY_BLOCK("middle");
      {
        EASY_BLOCK("inner");
      }
    }
  }
  EASY_PROFILER_DISABLE;
  CHECK(!profiler::isEnabled());

  const std::string path = dump_path();
  CHECK(profiler::dumpBlocksToFile(path.c_str()) == 3);

  profiler::SerializedData serialized_blocks, serialized_descriptors;
  profiler::descriptors_list_t descriptors;
  profiler::blocks_t blocks;
  profiler::thread_blocks_tree_t trees;
  profiler::bookmarks_t bookmarks;
  profiler::BeginEndTime begin_end;
  uint32_t descriptors_count = 0;
  uint32_t version = 0;
  profiler::processid_t pid = 0;
  std::ostringstream log;
  const profiler::block_index_t read =
      fillTreesFromFile(path.c_str(), begin_end, serialized_blocks, serialized_descriptors, descriptors, blocks,
                        trees, bookmarks, descriptors_count, version, pid, true, log);
  std::remove(path.c_str());
  CHECK(read == 3);
  CHECK(log.str().empty());
  CHECK(version == 0x02010000u);
  CHECK(pid != 0);
  CHECK(blocks.size() == 3);
  CHECK(trees.size() == 1);
  if (failures != 0 || trees.size() != 1 || blocks.size() != 3)
    return 1;

  const profiler::BlocksTreeRoot& root = trees.begin()->second;
  CHECK(root.blocks_number == 3);
  CHECK(root.frames_number == 1);
  CHECK(root.depth == 3);
  CHECK(root.children.size() == 1);
  if (root.children.size() != 1)
    return 1;

  const profiler::BlocksTree& outer = blocks[root.children[0]];
  CHECK(std::strcmp(descriptor_name(descriptors, outer), "outer") == 0);
  CHECK(outer.children.size() == 1);
  if (outer.children.size() != 1)
    return 1;

  const profiler::BlocksTree& middle = blocks[outer.children[0]];
  CHECK(std::strcmp(descriptor_name(descriptors, middle), "middle") == 0);
  CHECK(middle.children.size() == 1);
  if (middle.children.size() != 1)
    return 1;

  const profiler::BlocksTree& inner = blocks[middle.children[0]];
  CHECK(std::strcmp(descriptor_name(descriptors, inner), "inner") == 0);
  CHECK(inner.children.empty());

  CHECK(outer.node->begin() <= middle.node->begin());
  CHECK(middle.node->begin() <= inner.node->begin());
  CHECK(inner.node->begin() <= inner.node->end());
  CHECK(inner.node->end() <= middle.node->end());
  CHECK(middle.node->end() <= outer.node->end());
  CHECK(begin_end.beginTime <= outer.node->begin());
  CHECK(outer.node->end() <= begin_end.endTime);

  return failures == 0 ? 0 : 1;
}
