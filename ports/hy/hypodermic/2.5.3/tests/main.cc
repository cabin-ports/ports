#include <Hypodermic/Hypodermic.h>

#include <cstdio>
#include <memory>
#include <string>
#include <utility>

namespace app {

struct IWriter {
  virtual ~IWriter() = default;
  virtual std::string write(const std::string &s) = 0;
};

struct Writer : IWriter {
  std::string write(const std::string &s) override { return "[" + s + "]"; }
};

struct Service {
  explicit Service(std::shared_ptr<IWriter> w) : writer(std::move(w)) {}
  std::shared_ptr<IWriter> writer;
};

} // namespace app

namespace {

int failures = 0;

void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
  }
}

} // namespace

using namespace app;

int main() {
  {
    Hypodermic::ContainerBuilder builder;
    builder.registerType<Writer>().as<IWriter>().singleInstance();
    builder.registerType<Service>();
    auto container = builder.build();

    auto a = container->resolve<Service>();
    auto b = container->resolve<Service>();
    check(a && b, "service resolves");
    check(a != b, "default registration gives distinct instances");
    check(a->writer == b->writer, "singleInstance is shared");
    check(a->writer->write("hi") == "[hi]", "injected writer output");
  }
  {
    Hypodermic::ContainerBuilder builder;
    builder.registerType<Writer>().as<IWriter>();
    auto container = builder.build();
    check(container->resolve<IWriter>() != container->resolve<IWriter>(),
          "default registration of interface gives two pointers");
  }
  {
    Hypodermic::ContainerBuilder builder;
    auto container = builder.build();
    std::string message;
    try {
      container->resolve<IWriter>();
    } catch (const Hypodermic::ResolutionException &e) {
      message = e.message();
    }
    check(message == "Unable to resolve app.IWriter",
          "unregistered interface throws ResolutionException");
  }
  return failures == 0 ? 0 : 1;
}
