#pragma once
// Asks the router to let a UDP port through to this computer (UPnP IGD): so friends can join over the internet with
// the lobby code and nobody has to set anything up. Slow and blocking: call these from a thread of their own. When the
// router does not offer it, they just say so.
#include <stdbool.h>
#include <stdint.h>

typedef struct {
  uint32_t router;              // its address on the LAN
  uint16_t http_port;
  char path[256], service[80];  // where and what to ask
  uint32_t lan_ip;              // this computer
  uint16_t port, outside_port;  // the same, unless the router had given that one to someone else
  uint32_t public_ip;           // the router's own address; 0 when it did not tell
} UpnpPort;

// Up to about 5 seconds.
bool upnp_open(UpnpPort *p, uint32_t lan_ip, uint16_t port);
// The router forgets a port after an hour, should this computer just vanish: ask again before that.
enum { UPNP_LEASE = 3600 };
bool upnp_renew(UpnpPort *p);
void upnp_close(const UpnpPort *p);
