#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include <libsersi/entity_information/EntityStatePdu.h>
#include <libsersi/utils/DataStream.h>
#include <libsersi/utils/PduBank.h>
#include <libsersi/warfare/FirePdu.h>

static int failures = 0;

#define CHECK(cond)                                         \
  do {                                                      \
    if (!(cond)) {                                          \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                           \
    }                                                       \
  } while (0)

int main() {
  dis::EntityStatePdu pdu;
  pdu.SetExerciseId(7);
  pdu.SetTimestamp(0x01020304);
  dis::EntityID id;
  id.SetSite(1);
  id.SetApplication(2);
  id.SetEntity(3);
  pdu.SetEntityId(id);
  pdu.SetForceId(2);
  dis::Vector3Double loc;
  loc.SetX(1.5);
  loc.SetY(-2.25);
  loc.SetZ(1000.0);
  pdu.SetEntityLocation(loc);

  // 12-byte PDU header plus 132-byte Entity State body, no articulation parameters.
  dis::DataStream ds(dis::kBig);
  pdu.Marshal(ds);
  CHECK(pdu.GetMarshalledSize() == 144);
  CHECK(ds.Size() == 144);
  CHECK(ds[0] == 6);  // protocol version
  CHECK(ds[1] == 7);  // exercise id
  CHECK(ds[2] == 1);  // PDU type: Entity State
  CHECK(ds[3] == 1);  // protocol family: Entity Information
  CHECK(ds[4] == 1 && ds[5] == 2 && ds[6] == 3 && ds[7] == 4);  // big-endian timestamp
  CHECK(ds[12] == 0 && ds[13] == 1 && ds[14] == 0 && ds[15] == 2 &&
        ds[16] == 0 && ds[17] == 3);  // entity id
  CHECK(ds[18] == 2);  // force id
  CHECK(ds[48] == 0x3F && ds[49] == static_cast<char>(0xF8) && ds[50] == 0);  // 1.5 as a big-endian double

  dis::EntityStatePdu out;
  out.Unmarshal(ds);
  CHECK(out.GetExerciseId() == 7);
  CHECK(out.GetTimestamp() == 0x01020304);
  CHECK(out.GetForceId() == 2);
  CHECK(out.GetEntityId().GetSite() == 1);
  CHECK(out.GetEntityId().GetApplication() == 2);
  CHECK(out.GetEntityId().GetEntity() == 3);
  CHECK(out.GetEntityLocation().GetX() == 1.5);
  CHECK(out.GetEntityLocation().GetY() == -2.25);
  CHECK(out.GetEntityLocation().GetZ() == 1000.0);
  CHECK(out == pdu);

  // Little-endian streams swap the same fields.
  dis::DataStream le(dis::kLittle);
  pdu.Marshal(le);
  CHECK(le.Size() == 144);
  CHECK(le[4] == 4 && le[5] == 3 && le[6] == 2 && le[7] == 1);

  // Another PDU type, through the PDU bank and a round trip.
  dis::Pdu* fire = dis::PduBank::GetStaticPDU(dis::kFire);
  CHECK(fire != nullptr && fire->GetPduType() == 2 && fire->GetProtocolFamily() == 2);

  dis::FirePdu f;
  f.SetFireMissionIndex(42);
  f.SetRange(1500.5f);
  dis::DataStream fs(dis::kBig);
  f.Marshal(fs);
  dis::FirePdu fo;
  fo.Unmarshal(fs);
  CHECK(fo.GetFireMissionIndex() == 42);
  CHECK(fo.GetRange() == 1500.5f);
  CHECK(fo.GetPduType() == 2);

  return failures == 0 ? 0 : 1;
}
