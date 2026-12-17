#include "oatpp-mongo/bson/Types.hpp"
#include "oatpp-mongo/bson/mapping/ObjectMapper.hpp"
#include "oatpp/core/base/Environment.hpp"

namespace bson = oatpp::mongo::bson;

static int testBson() {
  using Document = oatpp::Fields<bson::ObjectId>;
  v_char8 bytes[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
  const Document document = {{"_id", bson::type::ObjectId(bytes)}};
  const char expected[] = {
    22, 0, 0, 0, 0x07, '_', 'i', 'd', 0,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0
  };

  bson::mapping::ObjectMapper mapper;
  const auto encoded = mapper.writeToString(document);
  if (encoded != oatpp::String(expected, sizeof expected))
    return 1;

  const auto decoded = mapper.readFromString<Document>(encoded);
  if (!decoded || decoded->size() != 1)
    return 2;
  const auto id = decoded.getValueByKey("_id");
  return id && id->toString() == "000102030405060708090a0b" ? 0 : 3;
}

int main() {
  oatpp::base::Environment::init();
  const int result = testBson();
  oatpp::base::Environment::destroy();
  return result;
}
