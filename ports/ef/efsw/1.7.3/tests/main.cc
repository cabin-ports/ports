#include <efsw/efsw.hpp>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#define SEP "\\"
#else
#include <sys/stat.h>
#include <unistd.h>
#define SEP "/"
#endif

namespace {

int failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__,    \
                   #cond);                                                     \
      ++failures;                                                              \
    }                                                                          \
  } while (0)

// Records the actions the watcher's thread reports.
class Listener : public efsw::FileWatchListener {
public:
  void handleFileAction(efsw::WatchID, const std::string&,
                        const std::string& filename, efsw::Action action,
                        const std::string&) override {
    std::lock_guard<std::mutex> lock(mutex_);
    actions_.emplace_back(filename, action);
  }

  // Polls every 10 ms, for at most `ms` milliseconds, for `action` on `name`.
  bool waitFor(const std::string& name, efsw::Action action, int ms) {
    for (int waited = 0; waited <= ms; waited += 10) {
      {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& seen : actions_)
          if (seen.first == name && seen.second == action)
            return true;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
  }

private:
  std::mutex mutex_;
  std::vector<std::pair<std::string, efsw::Action>> actions_;
};

bool touch(const std::string& path) {
  std::FILE* f = std::fopen(path.c_str(), "w");
  if (f == nullptr)
    return false;
  std::fputs("cabin", f);
  return std::fclose(f) == 0;
}

// Makes a fresh directory under the system's temporary directory and returns
// its path with symbolic links resolved (FSEvents reports real paths), or ""
// on failure.
std::string makeDir(const char* name) {
#if defined(_WIN32)
  char base[MAX_PATH + 1];
  DWORD n = GetTempPathA(sizeof base, base);
  if (n == 0 || n > MAX_PATH)
    return "";
  std::string dir = std::string(base) + "cabin-efsw-" + name + "-" +
                    std::to_string(GetCurrentProcessId());
  return CreateDirectoryA(dir.c_str(), nullptr) ? dir : "";
#else
  const char* base = std::getenv("TMPDIR");
  if (base == nullptr || *base == '\0')
    base = "/tmp";
  std::string dir = std::string(base) + "/cabin-efsw-" + name + "-" +
                    std::to_string(static_cast<long>(getpid()));
  if (mkdir(dir.c_str(), 0700) != 0)
    return "";
  char* real = realpath(dir.c_str(), nullptr);
  if (real == nullptr)
    return "";
  dir = real;
  std::free(real);
  return dir;
#endif
}

void removeDir(const std::string& dir) {
#if defined(_WIN32)
  RemoveDirectoryA(dir.c_str());
#else
  rmdir(dir.c_str());
#endif
}

} // namespace

int main() {
  // The generic backend polls directory snapshots, here every 100 ms.
  {
    std::string dir = makeDir("generic");
    CHECK(!dir.empty());
    if (dir.empty())
      return 1;
    std::string probe = dir + SEP "probe.txt";
    Listener listener;
    efsw::FileWatcher watcher(true, 100);

    CHECK(watcher.addWatch(dir + SEP "missing", &listener, false) ==
          efsw::Errors::FileNotFound);
    CHECK(efsw::Errors::Log::getLastErrorLog() ==
          "File not found ( " + dir + SEP "missing" SEP " )");

    efsw::WatchID id = watcher.addWatch(dir, &listener, false);
    CHECK(id > 0);
    CHECK(watcher.addWatch(dir, &listener, false) ==
          efsw::Errors::FileRepeated);
    std::vector<std::string> dirs = watcher.directories();
    CHECK(dirs.size() == 1 && dirs[0] == dir + SEP);

    watcher.watch();
    CHECK(touch(probe));
    CHECK(listener.waitFor("probe.txt", efsw::Actions::Add, 10000));

    watcher.removeWatch(id);
    CHECK(watcher.directories().empty());
    std::remove(probe.c_str());
    removeDir(dir);
  }

  // The platform's backend: inotify, FSEvents or ReadDirectoryChangesW.
  {
    std::string dir = makeDir("native");
    CHECK(!dir.empty());
    if (dir.empty())
      return 1;
    std::string probe = dir + SEP "native.txt";
    Listener listener;
    efsw::FileWatcher watcher;

    efsw::WatchID id = watcher.addWatch(dir, &listener, false);
    CHECK(id > 0);
    watcher.watch();
    CHECK(touch(probe));
    CHECK(listener.waitFor("native.txt", efsw::Actions::Add, 10000));

    watcher.removeWatch(id);
    std::remove(probe.c_str());
    removeDir(dir);
  }

  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("efsw ok");
  return 0;
}
