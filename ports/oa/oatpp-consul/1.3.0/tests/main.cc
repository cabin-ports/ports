#include "oatpp-consul/Client.hpp"
#include "oatpp/core/base/Environment.hpp"

static int checkMapper() {
  // A null request executor keeps the client offline.
  auto client = oatpp::consul::Client::createShared(nullptr);
  auto mapper = client->getObjectMapper();
  if (!mapper) return 1;

  auto entry = mapper->readFromString<oatpp::Object<oatpp::consul::rest::KVMetadata>>(
      R"({"Key":"mode","Extra":true,"Value":"b24="})");
  if (!entry || entry->key != "mode" || !entry->value) return 2;
  if (entry->getValueDecoded() != "on") return 3;

  entry->value = nullptr;
  return mapper->writeToString(entry) == R"({"Key":"mode"})" ? 0 : 4;
}

int main() {
  oatpp::base::Environment::init();
  int result = checkMapper();
  oatpp::base::Environment::destroy();
  return result;
}
