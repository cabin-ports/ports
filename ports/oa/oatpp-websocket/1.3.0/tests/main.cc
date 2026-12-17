#include "oatpp-websocket/Handshaker.hpp"
#include "oatpp/core/base/Environment.hpp"

static int checkHandshake() {
  using oatpp::websocket::Handshaker;

  // RFC 6455, section 1.3, opening handshake.
  Handshaker::Headers request;
  request.put("Upgrade", "websocket");
  request.put("Connection", "Upgrade");
  request.put("Sec-WebSocket-Version", "13");
  request.put("Sec-WebSocket-Key", "dGhlIHNhbXBsZSBub25jZQ==");

  auto response = Handshaker::serversideHandshake(request, nullptr);
  if (!response || response->getStatus().code != 101) return 1;
  if (response->getHeader("Sec-WebSocket-Accept") != "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") return 2;

  const auto& status = response->getStatus();
  auto incoming = Handshaker::IncomingResponse::createShared(
      status.code, status.description, response->getHeaders(), nullptr, nullptr);
  if (Handshaker::clientsideConfirmHandshake(request, incoming) != Handshaker::STATUS_OK) return 3;

  incoming->putOrReplaceHeader("Sec-WebSocket-Accept", "S3pPLMBiTxaQ9kYGzzhZRbK+xOo=");
  if (Handshaker::clientsideConfirmHandshake(request, incoming) !=
      Handshaker::STATUS_SERVER_WRONG_KEY) return 4;
  return 0;
}

int main() {
  oatpp::base::Environment::init();
  int result = checkHandshake();
  oatpp::base::Environment::destroy();
  return result;
}
