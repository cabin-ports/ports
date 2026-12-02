#include <dukglue/dukglue.h>

#include <cstdio>
#include <string>

static int failures;

#define CHECK(cond)                                                \
  do {                                                             \
    if (!(cond)) {                                                 \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                                  \
    }                                                              \
  } while (0)

static int square(int a) { return a * a; }

class Dog {
 public:
  explicit Dog(const char* name) : name_(name) {}
  std::string getName() const { return name_; }
  int getAge() const { return age_; }
  void setAge(int age) { age_ = age; }

 private:
  std::string name_;
  int age_ = 0;
};

int main() {
  duk_context* ctx = duk_create_heap_default();
  if (ctx == nullptr) {
    std::fprintf(stderr, "duk_create_heap_default failed\n");
    return 1;
  }

  dukglue_register_function(ctx, &square, "square");
  CHECK(dukglue_peval<int>(ctx, "square(7)") == 49);

  dukglue_register_constructor_managed<Dog, const char*>(ctx, "Dog");
  dukglue_register_method(ctx, &Dog::getName, "getName");
  dukglue_register_property(ctx, &Dog::getAge, &Dog::setAge, "age");
  CHECK(dukglue_peval<std::string>(ctx, "var d = new Dog('Fido'); d.getName()") == "Fido");
  CHECK(dukglue_peval<int>(ctx, "d.age = 7; d.age") == 7);

  Dog dog("Rex");
  dukglue_push(ctx, &dog);
  Dog* out = nullptr;
  dukglue_read(ctx, -1, &out);
  CHECK(out == &dog);
  duk_pop(ctx);

  bool threw = false;
  try {
    dukglue_peval<int>(ctx, "throw new Error('x')");
  } catch (const DukErrorException&) {
    threw = true;
  }
  CHECK(threw);

  duk_destroy_heap(ctx);
  return failures == 0 ? 0 : 1;
}
