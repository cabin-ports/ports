// main() comes from the library, which runs cpp_main and turns what escapes
// it into an exit code: run again on a function that throws, the monitor
// must report the exception rather than let it through.
#include <boost/cstdlib.hpp>
#include <boost/test/prg_exec_monitor.hpp>

#include <cstdio>
#include <stdexcept>

namespace {

int succeeds(int, char*[]) { return 0; }
int fails(int, char*[]) { return 15; }
int throws(int, char*[]) { throw std::runtime_error("escaped"); }

bool ok = true;

void expect(int got, int want, const char* what) {
  if (got != want) {
    std::fprintf(stderr, "FAIL: %s: %d, want %d\n", what, got, want);
    ok = false;
  }
}

}  // namespace

int cpp_main(int argc, char* argv[]) {
  expect(boost::prg_exec_monitor_main(succeeds, argc, argv), boost::exit_success, "success");
  expect(boost::prg_exec_monitor_main(fails, argc, argv), boost::exit_failure, "error code");
  expect(boost::prg_exec_monitor_main(throws, argc, argv), boost::exit_exception_failure,
         "exception");
  return ok ? 0 : 1;
}
