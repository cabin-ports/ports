#include <dis7/EntityID.h>
#include <dis7/utils/DataStream.h>

int main() {
  DIS::EntityID id;
  id.getSimulationAddress().setSite(0x1234);
  id.getSimulationAddress().setApplication(0x5678);
  id.setEntityNumber(0x9abc);

  DIS::DataStream stream(DIS::BIG);
  id.marshal(stream);
  const unsigned char expected[] = {0x12, 0x34, 0x56, 0x78, 0x9a, 0xbc};
  if (id.getMarshalledSize() != 6 || stream.size() != sizeof expected ||
      stream.GetReadPos() != 0)
    return 1;
  for (unsigned i = 0; i < sizeof expected; ++i)
    if (static_cast<unsigned char>(stream[i]) != expected[i])
      return 2;

  DIS::EntityID decoded;
  decoded.unmarshal(stream);
  if (decoded.getSimulationAddress().getSite() != 0x1234 ||
      decoded.getSimulationAddress().getApplication() != 0x5678 ||
      decoded.getEntityNumber() != 0x9abc || stream.GetReadPos() != sizeof expected)
    return 3;
  return 0;
}
