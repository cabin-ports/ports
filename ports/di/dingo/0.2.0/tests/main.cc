#include <dingo/container.h>
#include <dingo/storage/shared.h>
#include <dingo/storage/unique.h>

#include <cstdio>
#include <memory>
#include <utility>

namespace {

int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__,      \
                   __LINE__, #cond);                                   \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

struct A {
  A() { ++created; }
  static int created;
  int value = 7;
};
int A::created = 0;
struct B {
  B(A& a, std::shared_ptr<A> sa) : ref(a), shared(std::move(sa)) {}
  A& ref;
  std::shared_ptr<A> shared;
};
struct C {
  C(B* b, A& a) : b(b), a(a) {}
  B* b;
  A& a;
};

struct U {
  U() { ++created; }
  static int created;
};
int U::created = 0;

struct IGreeter {
  virtual ~IGreeter() = default;
  virtual int id() const = 0;
};
struct Greeter : IGreeter {
  int id() const override { return 42; }
};

struct Unregistered {
  Unregistered() {}
};

}  // namespace

int main() {
  using namespace dingo;

  container<> c;
  c.register_type<scope<shared>, storage<std::shared_ptr<A>>>();
  c.register_type<scope<shared>, storage<std::unique_ptr<B>>>();
  c.register_type<scope<unique>, storage<C>>();

  // Shared scope: every C receives the same A and B; unique scope: C differs.
  C c1 = c.resolve<C>();
  C c2 = c.resolve<C>();
  CHECK(A::created == 1);
  CHECK(&c1.a == &c2.a);
  CHECK(c1.b == c2.b);
  CHECK(&c1.b->ref == &c1.a);
  CHECK(c1.b->shared.get() == &c1.a);
  CHECK(c1.a.value == 7);
  CHECK(&c.resolve<A&>() == &c1.a);

  // Unique scope builds a new instance per resolve.
  c.register_type<scope<unique>, storage<U>>();
  c.resolve<U>();
  c.resolve<U>();
  CHECK(U::created == 2);

  // invoke() injects the registered instances into an arbitrary callable.
  int sum = c.invoke([](A& a, B* b) { return a.value + b->ref.value; });
  CHECK(sum == 14);

  // Interface registration resolves through the interface.
  c.register_type<scope<shared>, storage<Greeter>, interfaces<IGreeter>>();
  IGreeter& g = c.resolve<IGreeter&>();
  CHECK(g.id() == 42);
  CHECK(dynamic_cast<Greeter*>(&g) != nullptr);

  bool not_found = false;
  try {
    c.resolve<Unregistered&>();
  } catch (const type_not_found_exception&) {
    not_found = true;
  }
  CHECK(not_found);

  bool duplicate = false;
  try {
    c.register_type<scope<shared>, storage<std::shared_ptr<A>>>();
  } catch (const type_already_registered_exception&) {
    duplicate = true;
  }
  CHECK(duplicate);

  return failures == 0 ? 0 : 1;
}
