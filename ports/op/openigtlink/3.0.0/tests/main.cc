#include <igtlClientSocket.h>
#include <igtlCommandMessage.h>
#include <cstring>

int main() {
  if (igtl::ClientSocket::New()->GetConnected())
    return 1;

  auto sent = igtl::CommandMessage::New();
  sent->SetMessageID(17);
  sent->SetCommandId(0x1020304);
  sent->SetCommandName("Ping");
  sent->SetCommandContent("<Ping/>");
  if (!sent->Pack())
    return 2;

  auto received = igtl::CommandMessage::New();
  received->InitPack();
  std::memcpy(received->GetPackPointer(), sent->GetPackPointer(), IGTL_HEADER_SIZE);
  if (received->Unpack() != igtl::MessageBase::UNPACK_HEADER ||
      received->GetHeaderVersion() != IGTL_HEADER_VERSION_2 ||
      received->GetBodySizeToRead() != sent->GetPackBodySize())
    return 3;

  received->AllocatePack();
  std::memcpy(received->GetPackBodyPointer(), sent->GetPackBodyPointer(),
              sent->GetPackBodySize());
  if (received->Unpack(1) != igtl::MessageBase::UNPACK_BODY)
    return 4;
  return received->GetMessageID() != 17 || received->GetCommandId() != 0x1020304 ||
         received->GetCommandName() != "Ping" || received->GetCommandContent() != "<Ping/>";
}
