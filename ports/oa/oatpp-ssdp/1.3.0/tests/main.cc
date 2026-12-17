#include "oatpp-ssdp/SsdpMessage.hpp"
#include "oatpp/core/base/Environment.hpp"
#include "oatpp/core/data/stream/BufferStream.hpp"

#include <string>

static int checkMessage() {
  oatpp::ssdp::SsdpMessage message(nullptr);
  oatpp::data::stream::BufferOutputStream out;

  // Leave two bytes in the 65,507-byte datagram and write past its end.
  constexpr int limit = 65507;
  std::string payload(limit - 2, 'x');
  payload[1] = '\0';
  if (message.writeSimple(payload.data(), limit - 2) != limit - 2) return 1;
  if (message.writeSimple("\r\n!", 3) != 2) return 2;
  if (message.writeSimple("!", 1) != 0) return 3;
  if (message.flushToStream(&out) != limit) return 4;
  return *out.toString() == payload + "\r\n" ? 0 : 5;
}

int main() {
  oatpp::base::Environment::init();
  int result = checkMessage();
  oatpp::base::Environment::destroy();
  return result;
}
