// The bare name stays the Unit Test Framework while the features are on.
#define BOOST_TEST_MODULE framework
#include <boost/test/unit_test.hpp>

BOOST_AUTO_TEST_CASE(master_suite) {
  BOOST_TEST(boost::unit_test::framework::master_test_suite().p_name.get() == "framework");
}
