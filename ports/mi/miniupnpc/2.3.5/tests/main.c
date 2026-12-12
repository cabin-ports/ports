/* Offline checks: the sandbox and CI allow no sockets, so this covers the
 * parsers and the URL and error-string helpers, not discovery or the SOAP
 * commands. */
#include <miniupnpc/miniupnpc.h>
#include <miniupnpc/portlistingparse.h>
#include <miniupnpc/upnpcommands.h>
#include <miniupnpc/upnperrors.h>
#include <miniupnpc/upnpreplyparse.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

#define CHECK(expr)                                                      \
  do {                                                                   \
    if (!(expr)) {                                                       \
      fprintf(stderr, "main.c:%d: check failed: %s\n", __LINE__, #expr); \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

#define CHECK_STR(actual, expected) \
  CHECK((actual) != NULL && strcmp((actual), (expected)) == 0)

static const char root_desc[] =
    "<?xml version=\"1.0\"?>"
    "<root xmlns=\"urn:schemas-upnp-org:device-1-0\">"
    "<specVersion><major>1</major><minor>0</minor></specVersion>"
    "<URLBase>http://192.168.1.1:5000/</URLBase>"
    "<device>"
    "<deviceType>urn:schemas-upnp-org:device:InternetGatewayDevice:1</deviceType>"
    "<serviceList><service>"
    "<serviceType>urn:schemas-upnp-org:service:Layer3Forwarding:1</serviceType>"
    "<controlURL>/ctl/L3F</controlURL><eventSubURL>/evt/L3F</eventSubURL>"
    "<SCPDURL>/L3F.xml</SCPDURL>"
    "</service></serviceList>"
    "<deviceList><device>"
    "<deviceType>urn:schemas-upnp-org:device:WANDevice:1</deviceType>"
    "<serviceList><service>"
    "<serviceType>urn:schemas-upnp-org:service:WANCommonInterfaceConfig:1</serviceType>"
    "<controlURL>/ctl/CmnIfCfg</controlURL><eventSubURL>/evt/CmnIfCfg</eventSubURL>"
    "<SCPDURL>/WANCfg.xml</SCPDURL>"
    "</service></serviceList>"
    "<deviceList><device>"
    "<deviceType>urn:schemas-upnp-org:device:WANConnectionDevice:1</deviceType>"
    "<serviceList><service>"
    "<serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType>"
    "<controlURL>/ctl/IPConn</controlURL><eventSubURL>/evt/IPConn</eventSubURL>"
    "<SCPDURL>WANIPCn.xml</SCPDURL>"
    "</service><service>"
    "<serviceType>urn:schemas-upnp-org:service:WANPPPConnection:1</serviceType>"
    "<controlURL>/ctl/PPPConn</controlURL><eventSubURL>/evt/PPPConn</eventSubURL>"
    "<SCPDURL>/WANPPPCn.xml</SCPDURL>"
    "</service><service>"
    "<serviceType>urn:schemas-upnp-org:service:WANIPv6FirewallControl:1</serviceType>"
    "<controlURL>http://[fe80::1]:5000/ctl/IP6FCtl</controlURL>"
    "<eventSubURL>/evt/IP6FCtl</eventSubURL><SCPDURL>/WANIP6FC.xml</SCPDURL>"
    "</service></serviceList>"
    "</device></deviceList>"
    "</device></deviceList>"
    "<presentationURL>http://192.168.1.1/</presentationURL>"
    "</device></root>";

static void root_description(void) {
  struct IGDdatas data;
  struct UPNPUrls urls;

  memset(&data, 0, sizeof data);
  parserootdesc(root_desc, (int)strlen(root_desc), &data);
  CHECK_STR(data.urlbase, "http://192.168.1.1:5000/");
  CHECK_STR(data.presentationurl, "http://192.168.1.1/");
  CHECK_STR(data.CIF.servicetype,
            "urn:schemas-upnp-org:service:WANCommonInterfaceConfig:1");
  CHECK_STR(data.CIF.controlurl, "/ctl/CmnIfCfg");
  CHECK_STR(data.CIF.eventsuburl, "/evt/CmnIfCfg");
  CHECK_STR(data.CIF.scpdurl, "/WANCfg.xml");
  CHECK_STR(data.first.servicetype,
            "urn:schemas-upnp-org:service:WANIPConnection:1");
  CHECK_STR(data.first.controlurl, "/ctl/IPConn");
  CHECK_STR(data.first.scpdurl, "WANIPCn.xml");
  CHECK_STR(data.second.servicetype,
            "urn:schemas-upnp-org:service:WANPPPConnection:1");
  CHECK_STR(data.second.controlurl, "/ctl/PPPConn");
  CHECK_STR(data.IPv6FC.servicetype,
            "urn:schemas-upnp-org:service:WANIPv6FirewallControl:1");
  CHECK_STR(data.IPv6FC.controlurl, "http://[fe80::1]:5000/ctl/IP6FCtl");

  /* URLBase wins over the description's location; a relative URL gets a
   * slash, and an absolute one is kept. */
  memset(&urls, 0, sizeof urls);
  GetUPNPUrls(&urls, &data, "http://192.168.1.254/rootDesc.xml", 0);
  CHECK_STR(urls.rootdescURL, "http://192.168.1.254/rootDesc.xml");
  CHECK_STR(urls.controlURL, "http://192.168.1.1:5000/ctl/IPConn");
  CHECK_STR(urls.ipcondescURL, "http://192.168.1.1:5000/WANIPCn.xml");
  CHECK_STR(urls.controlURL_CIF, "http://192.168.1.1:5000/ctl/CmnIfCfg");
  CHECK_STR(urls.controlURL_6FC, "http://[fe80::1]:5000/ctl/IP6FCtl");
  FreeUPNPUrls(&urls);
  CHECK(urls.controlURL == NULL && urls.rootdescURL == NULL);

  /* Without URLBase, the description's location gives the base. */
  data.urlbase[0] = '\0';
  GetUPNPUrls(&urls, &data, "http://192.168.1.254:80/rootDesc.xml", 0);
  CHECK_STR(urls.controlURL, "http://192.168.1.254:80/ctl/IPConn");
  CHECK_STR(urls.ipcondescURL, "http://192.168.1.254:80/WANIPCn.xml");
  FreeUPNPUrls(&urls);
}

static void soap_replies(void) {
  static const char entry[] =
      "<?xml version=\"1.0\"?>"
      "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
      "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
      "<s:Body><u:GetSpecificPortMappingEntryResponse "
      "xmlns:u=\"urn:schemas-upnp-org:service:WANIPConnection:1\">"
      "<NewInternalPort>8080</NewInternalPort>"
      "<NewInternalClient>192.168.1.20</NewInternalClient>"
      "<NewEnabled>1</NewEnabled>"
      "<NewPortMappingDescription>web server</NewPortMappingDescription>"
      "<NewLeaseDuration>0</NewLeaseDuration>"
      "</u:GetSpecificPortMappingEntryResponse></s:Body></s:Envelope>";
  static const char fault[] =
      "<?xml version=\"1.0\"?>"
      "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
      "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
      "<s:Body><s:Fault><faultcode>s:Client</faultcode>"
      "<faultstring>UPnPError</faultstring><detail>"
      "<UPnPError xmlns=\"urn:schemas-upnp-org:control-1-0\">"
      "<errorCode>718</errorCode>"
      "<errorDescription>ConflictInMappingEntry</errorDescription>"
      "</UPnPError></detail></s:Fault></s:Body></s:Envelope>";
  struct NameValueParserData pdata;
  const char* code;

  ParseNameValue(entry, (int)strlen(entry), &pdata);
  CHECK_STR(GetValueFromNameValueList(&pdata, "NewInternalPort"), "8080");
  CHECK_STR(GetValueFromNameValueList(&pdata, "NewInternalClient"),
            "192.168.1.20");
  CHECK_STR(GetValueFromNameValueList(&pdata, "NewEnabled"), "1");
  CHECK_STR(GetValueFromNameValueList(&pdata, "NewPortMappingDescription"),
            "web server");
  CHECK_STR(GetValueFromNameValueList(&pdata, "NewLeaseDuration"), "0");
  CHECK(GetValueFromNameValueList(&pdata, "NewExternalPort") == NULL);
  ClearNameValueList(&pdata);
  CHECK(pdata.l_head == NULL);

  ParseNameValue(fault, (int)strlen(fault), &pdata);
  CHECK_STR(GetValueFromNameValueList(&pdata, "faultcode"), "s:Client");
  CHECK_STR(GetValueFromNameValueList(&pdata, "faultstring"), "UPnPError");
  code = GetValueFromNameValueList(&pdata, "errorCode");
  CHECK_STR(code, "718");
  if (code != NULL) {
    CHECK_STR(strupnperror(atoi(code)), "ConflictInMappingEntry");
  }
  ClearNameValueList(&pdata);
}

static void error_strings(void) {
  CHECK_STR(strupnperror(UPNPCOMMAND_SUCCESS), "Success");
  CHECK_STR(strupnperror(UPNPCOMMAND_UNKNOWN_ERROR), "Miniupnpc Unknown Error");
  CHECK_STR(strupnperror(UPNPCOMMAND_INVALID_ARGS),
            "Miniupnpc Invalid Arguments");
  CHECK_STR(strupnperror(UPNPCOMMAND_HTTP_ERROR), "Miniupnpc HTTP error");
  CHECK_STR(strupnperror(UPNPCOMMAND_INVALID_RESPONSE),
            "Miniupnpc Invalid response");
  CHECK_STR(strupnperror(UPNPCOMMAND_MEM_ALLOC_ERROR),
            "Miniupnpc Memory allocation error");
  CHECK_STR(strupnperror(402), "Invalid Args");
  CHECK_STR(strupnperror(606), "Action not authorized");
  CHECK_STR(strupnperror(714), "NoSuchEntryInArray");
  CHECK_STR(strupnperror(12345), "UnknownError");
}

static void port_listing(void) {
  static const char listing[] =
      "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
      "<p:PortMappingList xmlns:p=\"urn:schemas-upnp-org:gw:WANIPConnection\">"
      "<p:PortMappingEntry>"
      "<p:NewRemoteHost></p:NewRemoteHost>"
      "<p:NewExternalPort>2345</p:NewExternalPort>"
      "<p:NewProtocol>TCP</p:NewProtocol>"
      "<p:NewInternalPort>2346</p:NewInternalPort>"
      "<p:NewInternalClient>192.168.1.137</p:NewInternalClient>"
      "<p:NewEnabled>1</p:NewEnabled>"
      "<p:NewDescription>game</p:NewDescription>"
      "<p:NewLeaseTime>345</p:NewLeaseTime>"
      "</p:PortMappingEntry>"
      "<p:PortMappingEntry>"
      "<p:NewRemoteHost>203.0.113.9</p:NewRemoteHost>"
      "<p:NewExternalPort>51001</p:NewExternalPort>"
      "<p:NewProtocol>UDP</p:NewProtocol>"
      "<p:NewInternalPort>51002</p:NewInternalPort>"
      "<p:NewInternalClient>192.168.1.20</p:NewInternalClient>"
      "<p:NewEnabled>0</p:NewEnabled>"
      "<p:NewDescription>voice</p:NewDescription>"
      "<p:NewLeaseTime>5000000000</p:NewLeaseTime>"
      "</p:PortMappingEntry>"
      "</p:PortMappingList>";
  struct PortMappingParserData pdata;
  struct PortMapping* pm;

  ParsePortListing(listing, (int)strlen(listing), &pdata);
  /* Entries come out last first. */
  pm = pdata.l_head;
  CHECK(pm != NULL);
  if (pm != NULL) {
    CHECK_STR(pm->remoteHost, "203.0.113.9");
    CHECK(pm->externalPort == 51001);
    CHECK_STR(pm->protocol, "UDP");
    CHECK(pm->internalPort == 51002);
    CHECK_STR(pm->internalClient, "192.168.1.20");
    CHECK(pm->enabled == 0);
    CHECK_STR(pm->description, "voice");
    CHECK(pm->leaseTime == 5000000000ULL);
    pm = pm->l_next;
    CHECK(pm != NULL);
  }
  if (pm != NULL) {
    CHECK_STR(pm->remoteHost, "");
    CHECK(pm->externalPort == 2345);
    CHECK_STR(pm->protocol, "TCP");
    CHECK(pm->internalPort == 2346);
    CHECK_STR(pm->internalClient, "192.168.1.137");
    CHECK(pm->enabled == 1);
    CHECK_STR(pm->description, "game");
    CHECK(pm->leaseTime == 345);
    CHECK(pm->l_next == NULL);
  }
  FreePortListing(&pdata);
  CHECK(pdata.l_head == NULL);
}

int main(void) {
  CHECK(MINIUPNPC_API_VERSION == 21);
  CHECK_STR(MINIUPNPC_VERSION, "2.3.5");
  root_description();
  soap_replies();
  error_strings();
  port_listing();
  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  printf("miniupnpc C consumer: all checks passed\n");
  return 0;
}
