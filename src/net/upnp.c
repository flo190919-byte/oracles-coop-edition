#include "net/upnp.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET Sock;
typedef int SockLen;
#define NO_SOCK INVALID_SOCKET
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int Sock;
typedef socklen_t SockLen;
#define NO_SOCK (-1)
#endif

enum { REPLY_MAX = 128 * 1024, SECONDS = 2, SERVICES = 4, SPARE_PORTS = 5 };
enum { ERROR_CONFLICT = 718, ERROR_ONLY_PERMANENT = 725 };

static void sock_close(Sock s) {
#ifdef _WIN32
  closesocket(s);
#else
  close(s);
#endif
}

static struct sockaddr_in addr_of(uint32_t ip, uint16_t port) {
  struct sockaddr_in a;
  memset(&a, 0, sizeof a);
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(ip);
  a.sin_port = htons(port);
  return a;
}

// Waits until `s` can be read (or written to).
static bool ready(Sock s, bool to_write, int ms) {
  fd_set set, bad;
#ifndef _WIN32
  if (s >= FD_SETSIZE) return false;
#endif
  FD_ZERO(&set);
  FD_ZERO(&bad);
  FD_SET(s, &set);
  FD_SET(s, &bad);
  struct timeval t = {ms / 1000, ms % 1000 * 1000};
  return select((int)s + 1, to_write ? NULL : &set, to_write ? &set : NULL, &bad, &t) > 0 && FD_ISSET(s, &set);
}

// --- texts ------------------------------------------------------------------------------------------

// Like strstr, whatever the case; NULL when it is not before `end` (NULL: the end of the text).
static const char *find(const char *text, const char *what, const char *end) {
  size_t n = strlen(what);
  for (; *text && (!end || text + n <= end); text++) {
    size_t i = 0;
    while (i < n && tolower((unsigned char)text[i]) == tolower((unsigned char)what[i])) i++;
    if (i == n) return text;
  }
  return NULL;
}

// What stands between <name> and </name>.
static bool element(const char *text, const char *end, const char *name, char *out, size_t size) {
  char tag[64];
  snprintf(tag, sizeof tag, "<%s>", name);
  const char *from = find(text, tag, end);
  if (!from) return false;
  from += strlen(tag);
  while (isspace((unsigned char)*from)) from++;
  const char *to = strchr(from, '<');
  if (!to) return false;
  while (to > from && isspace((unsigned char)to[-1])) to--;
  if ((size_t)(to - from) >= size) return false;
  memcpy(out, from, (size_t)(to - from));
  out[to - from] = 0;
  return true;
}

static bool parse_ip(const char *s, uint32_t *ip, int *used) {
  unsigned a, b, c, d;
  int n = 0;
  if (sscanf(s, "%3u.%3u.%3u.%3u%n", &a, &b, &c, &d, &n) != 4 || a > 255 || b > 255 || c > 255 || d > 255) return false;
  *ip = a << 24 | b << 16 | c << 8 | d;
  if (used) *used = n;
  return true;
}

// "http://192.168.0.1:5000/rootDesc.xml", or only a path: then ip and port stay. Nothing with a blank or a control
// character in it, as it goes into a request.
static bool parse_url(const char *url, uint32_t *ip, uint16_t *port, char *path, size_t size) {
  for (const char *q = url; *q; q++) if ((unsigned char)*q <= ' ' || (unsigned char)*q >= 0x7f) return false;
  if (!strncmp(url, "http://", 7)) {
    int n;
    url += 7;
    if (!parse_ip(url, ip, &n)) return false;
    url += n;
    *port = 80;
    if (*url == ':') {
      char *end;
      long v = strtol(url + 1, &end, 10);
      if (v < 1 || v > 65535) return false;
      *port = (uint16_t)v;
      url = end;
    }
    if (*url && *url != '/') return false;
  } else if (strstr(url, "://")) return false;
  return snprintf(path, size, "%s%s", *url == '/' ? "" : "/", url) < (int)size;
}

// The services that forward ports in a router's description, the usual one first.
typedef struct { char type[80], path[256]; uint16_t port; } Service;
static int services(const char *xml, uint32_t router, uint16_t port, Service out[SERVICES]) {
  static const char *const wanted[] = {"WANIPConnection:", "WANPPPConnection:"};
  int n = 0;
  for (int k = 0; k < 2; k++) for (const char *at = xml; n < SERVICES && (at = find(at, "<service>", NULL)); at++) {
    const char *end = find(at, "</service>", NULL);
    char url[256];
    Service s = {.port = port};
    uint32_t ip = router;
    if (!end) break;
    if (!element(at, end, "serviceType", s.type, sizeof s.type) || !strstr(s.type, wanted[k]) || strpbrk(s.type, "\"\r\n<>&")) continue;
    if (!element(at, end, "controlURL", url, sizeof url) || !parse_url(url, &ip, &s.port, s.path, sizeof s.path) || ip != router) continue;
    out[n++] = s;
  }
  return n;
}

// --- asking -----------------------------------------------------------------------------------------

// One HTTP request, to the router only. The whole reply, to be freed; NULL when there is none.
static char *http(uint32_t ip, uint16_t port, const char *request) {
  Sock s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (s == NO_SOCK) return NULL;
#ifdef _WIN32
  u_long on = 1;
  ioctlsocket(s, FIONBIO, &on);
#else
  fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
  struct sockaddr_in to = addr_of(ip, port);
  char *reply = NULL;
  size_t n = 0, len = strlen(request);
  bool ok = connect(s, (struct sockaddr *)&to, sizeof to) == 0;
#ifdef _WIN32
  if (!ok) ok = WSAGetLastError() == WSAEWOULDBLOCK && ready(s, true, SECONDS * 1000);
#else
  if (!ok) ok = errno == EINPROGRESS && ready(s, true, SECONDS * 1000);
#endif
  while (ok && len) {
    int sent = ready(s, true, SECONDS * 1000) ? (int)send(s, request, len, 0) : -1;
    if (sent <= 0) ok = false; else { request += sent; len -= (size_t)sent; }
  }
  if (ok) reply = malloc(REPLY_MAX + 1);
  while (reply && n < REPLY_MAX && ready(s, false, SECONDS * 1000)) {
    int got = (int)recv(s, reply + n, REPLY_MAX - n, 0);
    if (got <= 0) break;
    n += (size_t)got;
  }
  sock_close(s);
  if (!n) { free(reply); return NULL; }
  reply[n] = 0;
  return reply;
}

static bool ok_reply(const char *reply) { return reply && !strncmp(reply, "HTTP/1.", 7) && reply[7] && !strncmp(reply + 8, " 200", 4); }

// Calls one of the service's actions. The reply to be freed; *error: the router's own number for what is wrong, 0 when done.
static char *call(const UpnpPort *p, const char *action, const char *arguments, int *error) {
  char body[1400], request[2400], host[24];
  snprintf(host, sizeof host, "%u.%u.%u.%u:%u", (unsigned)(p->router >> 24), (unsigned)(p->router >> 16 & 255), (unsigned)(p->router >> 8 & 255), (unsigned)(p->router & 255), p->http_port);
  snprintf(body, sizeof body, "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
           "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body></s:Envelope>\r\n",
           action, p->service, arguments, action);
  snprintf(request, sizeof request, "POST %s HTTP/1.0\r\nHost: %s\r\nContent-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"%s#%s\"\r\nContent-Length: %u\r\nConnection: close\r\n\r\n%s",
           p->path, host, p->service, action, (unsigned)strlen(body), body);
  char *reply = http(p->router, p->http_port, request), code[16];
  *error = ok_reply(reply) ? 0 : reply && element(reply, NULL, "errorCode", code, sizeof code) && atoi(code) > 0 ? atoi(code) : -1;
  return reply;
}

static int add(const UpnpPort *p, unsigned lease) {
  char arguments[700];
  int error;
  snprintf(arguments, sizeof arguments, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%u</NewExternalPort><NewProtocol>UDP</NewProtocol><NewInternalPort>%u</NewInternalPort>"
           "<NewInternalClient>%u.%u.%u.%u</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>Oracles</NewPortMappingDescription><NewLeaseDuration>%u</NewLeaseDuration>",
           p->outside_port, p->port, (unsigned)(p->lan_ip >> 24), (unsigned)(p->lan_ip >> 16 & 255), (unsigned)(p->lan_ip >> 8 & 255), (unsigned)(p->lan_ip & 255), lease);
  free(call(p, "AddPortMapping", arguments, &error));
  return error;
}

bool upnp_renew(UpnpPort *p) {
  int error = add(p, UPNP_LEASE);
  if (error == ERROR_ONLY_PERMANENT) error = add(p, 0);
  return !error;
}

void upnp_close(const UpnpPort *p) {
  char arguments[200];
  int error;
  snprintf(arguments, sizeof arguments, "<NewRemoteHost></NewRemoteHost><NewExternalPort>%u</NewExternalPort><NewProtocol>UDP</NewProtocol>", p->outside_port);
  free(call(p, "DeletePortMapping", arguments, &error));
}

// Tries what the device at this address offers.
static bool open_at(UpnpPort *p, const char *location, uint32_t from) {
  uint32_t ip = 0;
  uint16_t port = 80;
  char path[256], request[400];
  // only the device that answered, and only about itself
  if (strncmp(location, "http://", 7) || !parse_url(location, &ip, &port, path, sizeof path) || ip != from) return false;
  snprintf(request, sizeof request, "GET %s HTTP/1.0\r\nHost: %u.%u.%u.%u:%u\r\nConnection: close\r\n\r\n", path, (unsigned)(ip >> 24), (unsigned)(ip >> 16 & 255), (unsigned)(ip >> 8 & 255), (unsigned)(ip & 255), port);
  char *xml = http(ip, port, request);
  Service s[SERVICES];
  int n = ok_reply(xml) ? services(xml, ip, port, s) : 0;
  free(xml);
  for (int i = 0; i < n; i++) {
    p->router = ip;
    p->http_port = s[i].port;
    memcpy(p->path, s[i].path, sizeof p->path);
    memcpy(p->service, s[i].type, sizeof p->service);
    for (int spare = 0; spare < SPARE_PORTS && p->port + spare <= 65535; spare++) {
      p->outside_port = (uint16_t)(p->port + spare);
      int error = add(p, UPNP_LEASE);
      if (error == ERROR_ONLY_PERMANENT) error = add(p, 0);
      if (error == ERROR_CONFLICT) continue;
      if (error) break;
      char text[40];
      char *reply = call(p, "GetExternalIPAddress", "", &error);
      if (error || !element(reply, NULL, "NewExternalIPAddress", text, sizeof text) || !parse_ip(text, &p->public_ip, NULL)) p->public_ip = 0;
      free(reply);
      return true;
    }
  }
  return false;
}

bool upnp_open(UpnpPort *p, uint32_t lan_ip, uint16_t port) {
  static const char *const kinds[] = {"urn:schemas-upnp-org:device:InternetGatewayDevice:1", "urn:schemas-upnp-org:device:InternetGatewayDevice:2",
                                      "urn:schemas-upnp-org:service:WANIPConnection:1", "urn:schemas-upnp-org:service:WANPPPConnection:1"};
  memset(p, 0, sizeof *p);
  p->lan_ip = lan_ip;
  p->port = p->outside_port = port;
  Sock s = lan_ip ? socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP) : NO_SOCK;
  if (s == NO_SOCK) return false;
  struct sockaddr_in me = addr_of(lan_ip, 0), group = addr_of(0xeffffffa, 1900);        // 239.255.255.250
  struct in_addr by = me.sin_addr;
  bool done = false;
  char asked[8][256];
  int asks = 0;
  if (bind(s, (struct sockaddr *)&me, sizeof me) == 0) {
    setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, (const char *)&by, sizeof by);
    for (int round = 0; round < 3 && !done; round++) {
      for (int k = 0; k < 4; k++) {
        char search[300];
        int n = snprintf(search, sizeof search, "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: %s\r\n\r\n", kinds[k]);
        sendto(s, search, (size_t)n, 0, (struct sockaddr *)&group, sizeof group);
      }
      while (!done && ready(s, false, 1200)) {
        char text[2048], location[256];
        struct sockaddr_in from;
        SockLen size = sizeof from;
        int n = (int)recvfrom(s, text, sizeof text - 1, 0, (struct sockaddr *)&from, &size);
        if (n <= 0) break;
        text[n] = 0;
        const char *at = find(text, "\nLOCATION:", NULL);
        if (!at) continue;
        at += 10;
        while (*at == ' ' || *at == '\t') at++;
        size_t len = strcspn(at, "\r\n");
        if (len >= sizeof location) continue;
        memcpy(location, at, len);
        location[len] = 0;
        bool again = false;
        for (int i = 0; i < asks; i++) again |= !strcmp(asked[i], location);
        if (again || asks == 8) continue;
        memcpy(asked[asks++], location, len + 1);
        done = open_at(p, location, ntohl(from.sin_addr.s_addr));
      }
    }
  }
  sock_close(s);
  return done;
}
