#include <CSerialPort/SerialPort.h>
#include <CSerialPort/SerialPortInfo.h>
#include <CSerialPort/SerialPort_version.h>

#include <cstdio>
#include <cstring>
#include <vector>

using namespace itas109;

#ifdef _WIN32
static const char *kNoPort = "COM999";
#else
static const char *kNoPort = "/dev/cabin-ports-no-such-port";
#endif

static int failures = 0;

#define CHECK(cond)                                         \
  do {                                                      \
    if (!(cond)) {                                          \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                           \
    }                                                       \
  } while (0)

int main() {
  CSerialPort sp;
  CHECK(std::strcmp(CSERIALPORT_VERSION, "5.0.0.260619") == 0);
  CHECK(std::strcmp(sp.getVersion(),
                    "https://github.com/itas109/CSerialPort - v5.0.0.260619") == 0);

  CHECK(std::strcmp(CSerialPort::getErrorMsg(ErrorOK), "success") == 0);
  CHECK(std::strcmp(CSerialPort::getErrorMsg(ErrorOpenFailed), "open failed error") == 0);
  CHECK(std::strcmp(CSerialPort::getErrorMsg(12345), "undefined error code") == 0);

  sp.init(kNoPort, BaudRate115200, ParityEven, DataBits7,
          StopTwo, FlowHardware, 1024);
  CHECK(std::strcmp(sp.getPortName(), kNoPort) == 0);
  CHECK(sp.getBaudRate() == 115200);
  CHECK(sp.getParity() == ParityEven);
  CHECK(sp.getDataBits() == DataBits7);
  CHECK(sp.getStopBits() == StopTwo);
  CHECK(sp.getFlowControl() == FlowHardware);
  CHECK(sp.getReadBufferSize() == 1024);

  sp.setBaudRate(9600);
  sp.setParity(ParityNone);
  CHECK(sp.getBaudRate() == 9600);
  CHECK(sp.getParity() == ParityNone);

  CHECK(!sp.isOpen());
  CHECK(!sp.open());
  CHECK(!sp.isOpen());
  // Unix open() takes a lock file first and reports ErrorAlreadyOpen when no
  // lock directory is writable.
  CHECK(sp.getLastError() == ErrorNotExist || sp.getLastError() == ErrorAlreadyOpen);
  std::printf("open error %d: %s\n", sp.getLastError(), sp.getLastErrorMsg());
  sp.clearError();
  CHECK(sp.getLastError() == ErrorOK);

  std::vector<SerialPortInfo> ports = CSerialPortInfo::availablePortInfos();
  for (const SerialPortInfo &info : ports)
    CHECK(info.portName[0] != '\0');

  return failures ? 1 : 0;
}
