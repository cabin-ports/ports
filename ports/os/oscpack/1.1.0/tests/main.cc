#include <ip/IpEndpointName.h>
#include <osc/OscHostEndianness.h>
#include <osc/OscOutboundPacketStream.h>
#include <osc/OscReceivedElements.h>

#include <cstdio>
#include <cstring>

int main() {
  char buffer[64];
  osc::OutboundPacketStream out(buffer, sizeof buffer);
  out << osc::BeginMessage("/xy") << osc::int32(-256) << 1.5f << osc::EndMessage;

  const unsigned char expected[] = {
      '/', 'x', 'y', 0, ',', 'i', 'f', 0,
      0xff, 0xff, 0xff, 0, 0x3f, 0xc0, 0, 0,
  };
  if (out.Size() != sizeof expected ||
      std::memcmp(out.Data(), expected, sizeof expected) != 0)
    return 1;

  osc::ReceivedPacket packet(out.Data(), out.Size());
  osc::ReceivedMessage message(packet);
  if (std::strcmp(message.AddressPattern(), "/xy") != 0 ||
      std::strcmp(message.TypeTags(), "if") != 0)
    return 2;

  osc::int32 x = 0;
  float y = 0;
  message.ArgumentStream() >> x >> y >> osc::EndMessage;
  if (x != -256 || y != 1.5f)
    return 3;

  char endpoint[IpEndpointName::ADDRESS_AND_PORT_STRING_LENGTH];
  IpEndpointName(127, 0, 0, 1, 7000).AddressAndPortAsString(endpoint);
  if (std::strcmp(endpoint, "127.0.0.1:7000") != 0)
    return 4;

  std::puts("oscpack ok");
  return 0;
}
