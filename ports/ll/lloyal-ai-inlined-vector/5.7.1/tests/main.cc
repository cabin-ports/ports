// lloyal::InlinedVector: inline storage, spill to the heap, and the
// container operations, checked with exact values.
#include <inlined_vector.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>

namespace {

int failures = 0;

void check(bool ok, int line, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(expr) check(static_cast<bool>(expr), __LINE__, #expr)

}  // namespace

int main() {
  lloyal::InlinedVector<int, 4> v;
  v.push_back(1);
  v.push_back(2);
  v.push_back(3);
  v.emplace_back(4);
  CHECK(v.size() == 4);
  CHECK(v.capacity() == 4);

  v.push_back(5);
  CHECK(v.size() == 5);
  CHECK(v.capacity() > 4);
  for (int i = 0; i < 5; ++i) CHECK(v[i] == i + 1);

  bool threw = false;
  try {
    (void)v.at(10);
  } catch (const std::out_of_range&) {
    threw = true;
  }
  CHECK(threw);

  v.erase(v.begin());
  CHECK(v.size() == 4);
  CHECK(v.front() == 2);
  CHECK(v.back() == 5);

  v.insert(v.begin(), 0);
  CHECK(v.size() == 5);
  CHECK(v.front() == 0);
  CHECK(v[1] == 2);

  // The same edits while the contents are still inline.
  lloyal::InlinedVector<int, 8> w{1, 2, 3};
  w.erase(w.begin());
  CHECK(w.size() == 2);
  CHECK(w.front() == 2);
  CHECK(w.back() == 3);
  const int nine = 9;
  w.insert(w.begin(), nine);
  w.insert(w.begin() + 1, 7);
  CHECK(w.size() == 4);
  CHECK(w[0] == 9);
  CHECK(w[1] == 7);
  CHECK(w[2] == 2);
  CHECK(w[3] == 3);
  CHECK(w.capacity() == 8);

  lloyal::InlinedVector<int, 4> a{1, 2, 3};
  lloyal::InlinedVector<int, 4> b{1, 2, 3};
  lloyal::InlinedVector<int, 4> c{1, 2};
  CHECK(a == b);
  CHECK(!(a == c));
  CHECK(c < a);

  lloyal::InlinedVector<std::string, 2> s;
  s.push_back("a");
  s.push_back("b");
  s.push_back("c");
  CHECK(s.size() == 3);
  CHECK(s.front() == "a");
  CHECK(s[1] == "b");
  CHECK(s.back() == "c");

  v.pop_back();
  v.pop_back();
  v.pop_back();
  v.pop_back();
  CHECK(v.size() == 1);
  v.shrink_to_fit();
  CHECK(v.size() == 1);
  CHECK(v.front() == 0);

  return failures == 0 ? 0 : 1;
}
