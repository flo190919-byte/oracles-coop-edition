#pragma once
// A lobby code is a host's IPv4 address and port in letters a player can read out: 32 characters
// without I, L, O and U (typed ones are read as 1, 1, 0 and V), a checksum so a typo is caught, and
// dashes that do not count. Port 7777 is left out, so the usual code is XXXX-XXXX and one with
// another port XXXX-XXXX-XXXX.
#include <stdbool.h>
#include <stdint.h>

#define NET_DEFAULT_PORT 7777
#define LOBBY_CODE_SIZE 15      // with the dashes and the NUL

// ip: a.b.c.d is a << 24 | b << 16 | c << 8 | d.
void lobby_encode(uint32_t ip, uint16_t port, char out[LOBBY_CODE_SIZE]);
bool lobby_decode(const char *code, uint32_t *ip, uint16_t *port);
// A lobby code, or an address: "192.168.0.5" or "192.168.0.5:7777".
bool lobby_parse(const char *text, uint32_t *ip, uint16_t *port);
