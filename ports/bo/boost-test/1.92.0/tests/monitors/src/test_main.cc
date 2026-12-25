// main() and the one test case come from the library, which runs test_main
// under the framework's checks.
#include <boost/test/test_exec_monitor.hpp>
#include <boost/test/unit_test_suite.hpp>

#include <stdexcept>
#include <vector>

int test_main(int argc, char* argv[]) {
  const std::vector<int> v = {1, 2, 3};
  BOOST_CHECK(argc >= 1 && argv != nullptr);
  BOOST_CHECK_EQUAL(v[0] + v[1], v[2]);
  BOOST_CHECK_THROW(v.at(3), std::out_of_range);
  // The name the library's own init_unit_test_suite gives the program.
  BOOST_CHECK_EQUAL(boost::unit_test::framework::master_test_suite().p_name.get(), "Test Program");
  return 0;
}
