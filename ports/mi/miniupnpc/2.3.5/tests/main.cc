// The C API from C++, offline: the sandbox and CI allow no sockets, so this
// covers the description and reply parsers and the URL and error-string
// helpers.  ParsePortListing is left to main.c: its struct PortMapping has
// another layout in C++ (cabin.toml).
#include <miniupnpc/miniupnpc.h>
#include <miniupnpc/upnpcommands.h>
#include <miniupnpc/upnperrors.h>
#include <miniupnpc/upnpreplyparse.h>

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void check(bool ok, int line, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

bool same(const char* actual, const char* expected) {
  return actual != NULL && std::string(actual) == expected;
}

#define CHECK(expr) check((expr), __LINE__, #expr)

const std::string root_desc =
    "<?xml version=\"1.0\"?>"
    "<root xmlns=\"urn:schemas-upnp-org:device-1-0\">"
    "<device>"
    "<deviceType>urn:schemas-upnp-org:device:InternetGatewayDevice:1</deviceType>"
    "<deviceList><device>"
    "<deviceType>urn:schemas-upnp-org:device:WANDevice:1</deviceType>"
    "<serviceList><service>"
    "<serviceType>urn:schemas-upnp-org:service:WANCommonInterfaceConfig:1</serviceType>"
    "<controlURL>/upnp/control/WANCommonIFC1</controlURL>"
    "<eventSubURL>/upnp/event/WANCommonIFC1</eventSubURL>"
    "<SCPDURL>/gateicfgSCPD.xml</SCPDURL>"
    "</service></serviceList>"
    "<deviceList><device>"
    "<deviceType>urn:schemas-upnp-org:device:WANConnectionDevice:1</deviceType>"
    "<serviceList><service>"
    "<serviceType>urn:schemas-upnp-org:service:WANPPPConnection:1</serviceType>"
    "<controlURL>/upnp/control/WANPPPConn1</controlURL>"
    "<eventSubURL>/upnp/event/WANPPPConn1</eventSubURL>"
    "<SCPDURL>/gateconnSCPD.xml</SCPDURL>"
    "</service></serviceList>"
    "</device></deviceList>"
    "</device></deviceList>"
    "</device></root>";

void root_description() {
  IGDdatas data;
  std::memset(&data, 0, sizeof data);
  parserootdesc(root_desc.data(), static_cast<int>(root_desc.size()), &data);
  CHECK(same(data.urlbase, ""));
  CHECK(same(data.CIF.servicetype,
             "urn:schemas-upnp-org:service:WANCommonInterfaceConfig:1"));
  CHECK(same(data.CIF.controlurl, "/upnp/control/WANCommonIFC1"));
  CHECK(same(data.first.servicetype,
             "urn:schemas-upnp-org:service:WANPPPConnection:1"));
  CHECK(same(data.first.controlurl, "/upnp/control/WANPPPConn1"));
  CHECK(same(data.first.eventsuburl, "/upnp/event/WANPPPConn1"));
  CHECK(same(data.first.scpdurl, "/gateconnSCPD.xml"));
  CHECK(same(data.second.servicetype, ""));
  CHECK(same(data.IPv6FC.controlurl, ""));

  // Without URLBase, the description's location gives the base.
  UPNPUrls urls;
  GetUPNPUrls(&urls, &data, "http://10.0.0.138:49000/igddesc.xml", 0);
  CHECK(same(urls.rootdescURL, "http://10.0.0.138:49000/igddesc.xml"));
  CHECK(same(urls.controlURL, "http://10.0.0.138:49000/upnp/control/WANPPPConn1"));
  CHECK(same(urls.ipcondescURL, "http://10.0.0.138:49000/gateconnSCPD.xml"));
  CHECK(same(urls.controlURL_CIF,
             "http://10.0.0.138:49000/upnp/control/WANCommonIFC1"));
  FreeUPNPUrls(&urls);
  CHECK(urls.controlURL == NULL && urls.rootdescURL == NULL);
}

void soap_replies() {
  const std::string reply =
      "<?xml version=\"1.0\"?>"
      "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
      "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
      "<s:Body><u:GetStatusInfoResponse "
      "xmlns:u=\"urn:schemas-upnp-org:service:WANPPPConnection:1\">"
      "<NewConnectionStatus>Connected</NewConnectionStatus>"
      "<NewLastConnectionError>ERROR_NONE</NewLastConnectionError>"
      "<NewUptime>86400</NewUptime>"
      "</u:GetStatusInfoResponse></s:Body></s:Envelope>";
  const std::string fault =
      "<?xml version=\"1.0\"?>"
      "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
      "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
      "<s:Body><s:Fault><faultcode>s:Client</faultcode>"
      "<faultstring>UPnPError</faultstring><detail>"
      "<UPnPError xmlns=\"urn:schemas-upnp-org:control-1-0\">"
      "<errorCode>606</errorCode>"
      "<errorDescription>Action not authorized</errorDescription>"
      "</UPnPError></detail></s:Fault></s:Body></s:Envelope>";
  NameValueParserData pdata;

  ParseNameValue(reply.data(), static_cast<int>(reply.size()), &pdata);
  CHECK(same(GetValueFromNameValueList(&pdata, "NewConnectionStatus"), "Connected"));
  CHECK(same(GetValueFromNameValueList(&pdata, "NewLastConnectionError"),
             "ERROR_NONE"));
  CHECK(same(GetValueFromNameValueList(&pdata, "NewUptime"), "86400"));
  CHECK(GetValueFromNameValueList(&pdata, "errorCode") == NULL);
  ClearNameValueList(&pdata);
  CHECK(pdata.l_head == NULL);

  ParseNameValue(fault.data(), static_cast<int>(fault.size()), &pdata);
  const char* code = GetValueFromNameValueList(&pdata, "errorCode");
  CHECK(same(code, "606"));
  CHECK(same(GetValueFromNameValueList(&pdata, "errorDescription"),
             "Action not authorized"));
  if (code != NULL) {
    CHECK(same(strupnperror(std::atoi(code)), "Action not authorized"));
  }
  ClearNameValueList(&pdata);
}

void error_strings() {
  CHECK(same(strupnperror(UPNPCOMMAND_SUCCESS), "Success"));
  CHECK(same(strupnperror(UPNPCOMMAND_INVALID_ARGS), "Miniupnpc Invalid Arguments"));
  CHECK(same(strupnperror(UPNPCOMMAND_INVALID_RESPONSE), "Miniupnpc Invalid response"));
  CHECK(same(strupnperror(501), "Action Failed"));
  CHECK(same(strupnperror(718), "ConflictInMappingEntry"));
  CHECK(same(strupnperror(733), "InconsistentParameters"));
  CHECK(same(strupnperror(-100), "UnknownError"));
}

}  // namespace

int main() {
  CHECK(MINIUPNPC_API_VERSION == 21);
  CHECK(same(MINIUPNPC_VERSION, "2.3.5"));
  root_description();
  soap_replies();
  error_strings();
  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::printf("miniupnpc C++ consumer: all checks passed\n");
  return 0;
}
