// The bare name declares none of the overloads: it does not pass on their define.
#include <boost/charconv.hpp>

#ifdef BOOST_CHARCONV_HAS_QUADMATH
#error "the bare name must not carry the quadmath library's define"
#endif

#include <system_error>

int main() {
  double value = 0;
  const char text[] = "0.5";
  return boost::charconv::from_chars(text, text + 3, value).ec != std::errc() || value != 0.5;
}
