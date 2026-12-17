// Drives Nano::Signal through member, const member, free-function and functor
// slots, overload selection, automatic disconnection, return accumulation,
// and reentrant disconnection. All checks run on one thread.
#include <nano_signal_slot.hpp>

#include <cstdio>
#include <string>

namespace {

int failures = 0;

#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

struct Counter : Nano::Observer<> {
  int total = 0;
  void add(int v) { total += v; }
  int twice(int v) { return 2 * v; }
  int thrice(int v) { return 3 * v; }
  int offset(int v) const { return v + 100; }
  void over(int v) { total += 1000 * v; }
  void over(int v, int w) { total += v * w; }
};

int square(int x) { return x * x; }

struct Appender {
  std::string* out;
  void operator()(int v) { *out += std::to_string(v); }
};

struct Counter_TS : Nano::Observer<Nano::TS_Policy<>> {
  int total = 0;
  void add(int v) { total += v; }
};

template <typename Policy>
void check_reentrant_disconnect() {
  struct Counter_Safe : Nano::Observer<Policy> {
    Nano::Signal<void(int), Policy>* sig = nullptr;
    int hits = 0;
    void once(int) {
      ++hits;
      sig->template disconnect<&Counter_Safe::once>(*this);
    }
  };

  Counter_Safe sf1, sf2;
  Nano::Signal<void(int), Policy> ss;
  sf1.sig = sf2.sig = &ss;
  ss.template connect<&Counter_Safe::once>(sf1);
  ss.template connect<&Counter_Safe::once>(sf2);
  ss.fire(1);
  CHECK(sf1.hits == 1);
  CHECK(sf2.hits == 1);
  ss.fire(1);
  CHECK(sf1.hits + sf2.hits == 2);
  CHECK(ss.is_empty());
}

}  // namespace

int main() {
  Counter c;
  Nano::Signal<void(int)> s;
  CHECK(s.is_empty());
  s.connect<&Counter::add>(c);
  CHECK(!s.is_empty());
  s.fire(5);
  s.fire(7);
  CHECK(c.total == 12);
  s.disconnect<&Counter::add>(c);
  s.fire(100);
  CHECK(c.total == 12);
  CHECK(s.is_empty());

  // Overloaded members need the explicit class and member template arguments.
  Nano::Signal<void(int)> o1;
  Nano::Signal<void(int, int)> o2;
  o1.connect<Counter, &Counter::over>(c);
  o2.connect<Counter, &Counter::over>(c);
  c.total = 0;
  o1.fire(2);
  o2.fire(3, 4);
  CHECK(c.total == 2000 + 12);

  // Slot order is unspecified; the sum is not.
  Nano::Signal<int(int)> r;
  r.connect<&Counter::twice>(c);
  r.connect<&Counter::thrice>(c);
  r.connect<&Counter::offset>(c);
  int sum = 0;
  r.fire_accumulate([&](int v) { sum += v; }, 3);
  CHECK(sum == 6 + 9 + 103);

  Nano::Signal<int(int)> f;
  f.connect<&square>();
  sum = 0;
  f.fire_accumulate([&](int v) { sum += v; }, 7);
  CHECK(sum == 49);
  f.disconnect<&square>();
  CHECK(f.is_empty());

  // A functor is connected by pointer or reference and disconnected the same way.
  std::string out;
  Appender app{&out};
  Nano::Signal<void(int)> fn;
  fn.connect(app);
  fn.fire(4);
  fn.fire(2);
  CHECK(out == "42");
  fn.disconnect(app);
  fn.fire(9);
  CHECK(out == "42");

  // An observer's destruction disconnects it from every signal.
  {
    Counter d;
    s.connect<&Counter::add>(d);
    CHECK(!s.is_empty());
    CHECK(!d.is_empty());
  }
  CHECK(s.is_empty());

  // A signal's destruction disconnects its observers.
  Counter e;
  {
    Nano::Signal<void(int)> tmp;
    tmp.connect<&Counter::add>(e);
    CHECK(!e.is_empty());
  }
  CHECK(e.is_empty());

  // disconnect_all drops every connection of an observer.
  s.connect<&Counter::add>(c);
  CHECK(!s.is_empty());
  c.disconnect_all();
  CHECK(c.is_empty());
  CHECK(s.is_empty());
  CHECK(o1.is_empty());
  CHECK(o2.is_empty());
  CHECK(r.is_empty());
  c.total = 0;
  s.fire(1);
  o1.fire(1);
  o2.fire(1, 1);
  CHECK(c.total == 0);
  int calls = 0;
  r.fire_accumulate([&](int) { ++calls; }, 3);
  CHECK(calls == 0);

  Counter_TS t;
  Nano::Signal<void(int), Nano::TS_Policy<>> ts;
  ts.connect<&Counter_TS::add>(t);
  ts.fire(5);
  ts.fire(7);
  CHECK(t.total == 12);

  check_reentrant_disconnect<Nano::ST_Policy_Safe>();
  check_reentrant_disconnect<Nano::TS_Policy_Safe<>>();

  if (failures != 0) return 1;
  std::puts("nano-signal-slot: ok");
  return 0;
}
