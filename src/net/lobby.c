#include "net/lobby.h"
#include <stdio.h>
#include <string.h>

static const char letters[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

static uint32_t check_of(uint32_t ip, uint16_t port, int bits) {
  uint32_t h = 0x811c9dc5u;
  const uint8_t b[6] = {(uint8_t)(ip >> 24), (uint8_t)(ip >> 16), (uint8_t)(ip >> 8), (uint8_t)ip, (uint8_t)(port >> 8), (uint8_t)port};
  for (int i = 0; i < 6; i++) h = (h ^ b[i]) * 0x01000193u;
  h ^= h >> 15;
  return h & ((1u << bits) - 1);
}

void lobby_encode(uint32_t ip, uint16_t port, char out[LOBBY_CODE_SIZE]) {
  bool usual = port == NET_DEFAULT_PORT;
  // 40 bits: address, 8 of checksum. 60 bits: address, port, 12 of checksum.
  uint64_t v = usual ? (uint64_t)ip << 8 | check_of(ip, port, 8)
                     : (uint64_t)ip << 28 | (uint64_t)port << 12 | check_of(ip, port, 12);
  int n = usual ? 8 : 12, k = 0;
  for (int i = 0; i < n; i++) {
    if (i && i % 4 == 0) out[k++] = '-';
    out[k++] = letters[v >> (5 * (n - 1 - i)) & 31];
  }
  out[k] = 0;
}

static int value_of(char c) {
  if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
  if (c == 'O') c = '0';
  if (c == 'I' || c == 'L') c = '1';
  if (c == 'U') c = 'V';
  const char *p = c ? strchr(letters, c) : NULL;
  return p ? (int)(p - letters) : -1;
}

bool lobby_decode(const char *code, uint32_t *ip, uint16_t *port) {
  uint64_t v = 0;
  int n = 0;
  for (; *code; code++) {
    if (*code == '-' || *code == ' ' || *code == '\t' || *code == '\r' || *code == '\n') continue;
    int d = value_of(*code);
    if (d < 0 || n == 12) return false;
    v = v << 5 | (uint64_t)d;
    n++;
  }
  uint32_t a;
  uint16_t p = NET_DEFAULT_PORT;
  if (n == 8) {
    a = (uint32_t)(v >> 8);
    if ((v & 0xff) != check_of(a, p, 8)) return false;
  } else if (n == 12) {
    a = (uint32_t)(v >> 28);
    p = (uint16_t)(v >> 12);
    if ((v & 0xfff) != check_of(a, p, 12)) return false;
  } else return false;
  if (!a || !p) return false;
  *ip = a;
  *port = p;
  return true;
}

bool lobby_parse(const char *text, uint32_t *ip, uint16_t *port) {
  while (*text == ' ') text++;
  unsigned a, b, c, d, p = NET_DEFAULT_PORT;
  int end = 0;
  if (sscanf(text, "%3u.%3u.%3u.%3u%n", &a, &b, &c, &d, &end) == 4 && end) {
    const char *rest = text + end;
    int more = 0;
    if (*rest == ':') { if (sscanf(rest, ":%5u%n", &p, &more) != 1) return false; rest += more; }
    while (*rest == ' ' || *rest == '\r' || *rest == '\n') rest++;
    if (*rest || a > 255 || b > 255 || c > 255 || d > 255 || !p || p > 65535) return false;
    *ip = a << 24 | b << 16 | c << 8 | d;
    *port = (uint16_t)p;
    return *ip != 0;
  }
  return lobby_decode(text, ip, port);
}
