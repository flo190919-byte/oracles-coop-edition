// What a router's answers are read as (the parts of net/upnp.c that need no network).
#include "unit.h"
#include "../src/net/upnp.c"

static const char description[] =
  "HTTP/1.0 200 OK\r\n\r\n<?xml version=\"1.0\"?><root><device><serviceList>"
  "<service><serviceType>urn:schemas-upnp-org:service:WANCommonInterfaceConfig:1</serviceType><controlURL>/other</controlURL></service>"
  "<service><serviceType>urn:schemas-upnp-org:service:WANPPPConnection:1</serviceType><controlURL>ppp</controlURL></service>"
  "<service>\n <serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType>\n <controlURL>\n http://192.168.0.1:5001/ctl/IPConn </controlURL></service>"
  "<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:2</serviceType><controlURL>http://8.8.8.8/evil</controlURL></service>"
  "</serviceList></device></root>";

static void the_service_is_found(void) {
  Service s[SERVICES];
  ASSERT(ok_reply(description));
  ASSERT_EQ(services(description, 0xc0a80001, 5000, s), 2);     // the one on another computer is not
  ASSERT(!strcmp(s[0].type, "urn:schemas-upnp-org:service:WANIPConnection:1") && !strcmp(s[0].path, "/ctl/IPConn"));
  ASSERT_EQ(s[0].port, 5001);
  ASSERT(!strcmp(s[1].path, "/ppp"));
  ASSERT_EQ(s[1].port, 5000);
  ASSERT_EQ(services("<service><serviceType>x:WANIPConnection:1", 0xc0a80001, 80, s), 0);
}

static void addresses_are_read(void) {
  uint32_t ip = 0;
  uint16_t port = 0;
  char path[32];
  ASSERT(parse_url("http://10.0.0.1/a.xml", &ip, &port, path, sizeof path) && ip == 0x0a000001 && port == 80 && !strcmp(path, "/a.xml"));
  ASSERT(parse_url("http://10.0.0.1:1234", &ip, &port, path, sizeof path) && port == 1234 && !strcmp(path, "/"));
  ASSERT(!parse_url("http://router/a", &ip, &port, path, sizeof path));
  ASSERT(!parse_url("http://10.0.0.1:99999/", &ip, &port, path, sizeof path));
  ASSERT(!parse_url("/a\r\nHost: b", &ip, &port, path, sizeof path));
  ASSERT(!parse_url("/much-too-long-for-the-room-there-is-here", &ip, &port, path, sizeof path));
}

static void errors_are_read(void) {
  char code[16];
  ASSERT(!ok_reply("HTTP/1.1 500 Internal Server Error\r\n") && !ok_reply("HTTP") && !ok_reply(NULL));
  ASSERT(element("<errorCode>725</errorCode>", NULL, "errorCode", code, sizeof code) && atoi(code) == ERROR_ONLY_PERMANENT);
  ASSERT(!element("<errorCode>725", NULL, "errorCode", code, sizeof code));
}

int main(void) {
  RUN(the_service_is_found);
  RUN(addresses_are_read);
  RUN(errors_are_read);
  return 0;
}
