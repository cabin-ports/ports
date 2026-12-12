// The logging macros expand to nothing unless _DEBUG or LOGME_INRELEASE is
// defined (Logme/Types.h).
#define LOGME_INRELEASE
#include <Logme/Backend/CallbackBackend.h>
#include <Logme/Logme.h>

#include <cstdio>
#include <string>

static int failures;

#define CHECK(c)                                                         \
  do {                                                                   \
    if (!(c)) {                                                          \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

namespace {

struct Delivered {
  int count = 0;
  std::string text;
};

void Collect(Logme::Context& context, const Logme::ChannelPtr& owner,
             void* userData) {
  auto* delivered = static_cast<Delivered*>(userData);
  int nc = 0;
  const char* buffer = context.Apply(owner, owner->GetFlags(), nc);
  ++delivered->count;
  delivered->text.assign(buffer, static_cast<size_t>(nc));
}

}  // namespace

int main() {
  // JSON configuration goes through JsonCpp.  Loading replaces every channel,
  // so it runs before the callback channel is created.
  std::string error;
  CHECK(Logme::Instance->LoadConfiguration(
      R"({"channels": [{"name": "configured", "level": "warn"}]})",
      std::string(), &error));
  CHECK(error.empty());
  Logme::ChannelPtr configured =
      Logme::Instance->GetExistingChannel(Logme::ID{"configured"});
  CHECK(configured != nullptr);
  if (configured) CHECK(configured->GetFilterLevel() == Logme::LEVEL_WARN);

  CHECK(!Logme::Instance->LoadConfiguration("{", std::string(), &error));
  CHECK(!error.empty());
  CHECK(error != "JSON configuration support is not enabled");

  const Logme::ID ch{"cabin-test"};
  Logme::OutputFlags flags;
  flags.Value = 0;
  flags.Eol = false;
  Logme::ChannelPtr channel =
      Logme::Instance->CreateChannel(ch, flags, Logme::LEVEL_DEBUG);
  CHECK(channel != nullptr);
  if (!channel) return 1;
  channel->RemoveBackends();
  channel->SetFlags(flags);
  channel->SetFilterLevel(Logme::LEVEL_INFO);

  Delivered delivered;
  auto backend =
      std::make_shared<Logme::CallbackBackend>(channel, Collect, &delivered);
  channel->AddBackend(backend);
  CHECK(backend->FormatDetails() == "Callback=set");

  LogmeI(ch, "callback value=%d", 42);
  CHECK(delivered.count == 1);
  CHECK(delivered.text == "callback value=42");

  // Below the channel's filter level: not delivered.
  LogmeD(ch, "dropped %d", 1);
  CHECK(delivered.count == 1);

  fLogmeW(ch, "format {}+{}={}", 2, 3, 2 + 3);
  CHECK(delivered.count == 2);
  CHECK(delivered.text == "format 2+3=5");

  channel->SetFilterLevel(Logme::LEVEL_ERROR);
  LogmeW(ch, "dropped %s", "warning");
  CHECK(delivered.count == 2);
  LogmeE(ch, "error %s", "kept");
  CHECK(delivered.count == 3);
  CHECK(delivered.text == "error kept");

  return failures != 0;
}
