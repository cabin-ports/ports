#include <ctrl-c.h>

#include <csignal>
#include <cstdio>
#include <string>

using namespace CtrlCLibrary;

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__,      \
                   __LINE__, #cond);                                   \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

static std::string log_;
static int events_ = 0;

static std::function<bool(CtrlSignal)> Logger(char tag, bool stop) {
  return [tag, stop](CtrlSignal event) {
    if (event == kCtrlCSignal) {
      ++events_;
    }
    log_ += tag;
    return stop;
  };
}

int main() {
  const unsigned int a = SetCtrlCHandler(Logger('a', false));
  const unsigned int b = SetCtrlCHandler(Logger('b', false));
  CHECK(a != kErrorID);
  CHECK(b != kErrorID);
  CHECK(a != b);

#ifndef _WIN32
  // Delivering a console event on Windows would signal every process on the
  // console, so only registration is checked there.
  std::raise(SIGINT);
  CHECK(log_ == "ba");  // newest handler first, all run while they return false
  CHECK(events_ == 2);

  log_.clear();
  const unsigned int c = SetCtrlCHandler(Logger('c', true));
  CHECK(c != kErrorID && c != a && c != b);
  std::raise(SIGINT);
  CHECK(log_ == "c");  // a handler returning true stops the chain

  ResetCtrlCHandler(c);
  log_.clear();
  std::raise(SIGINT);
  CHECK(log_ == "ba");

  ResetCtrlCHandler(b);
  log_.clear();
  std::raise(SIGINT);
  CHECK(log_ == "a");
#endif

  // Resetting the last handler restores the default action, so do not raise.
  ResetCtrlCHandler(a);
#ifdef _WIN32
  ResetCtrlCHandler(b);
#endif

  const unsigned int again = SetCtrlCHandler(Logger('d', false));
  CHECK(again != kErrorID);
  ResetCtrlCHandler(again);

  if (failures == 0) {
    std::puts("ctrl-c ok");
  }
  return failures != 0;
}
