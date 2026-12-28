#include "net/net.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET Sock;
typedef int SockLen;
#define NO_SOCK INVALID_SOCKET
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int Sock;
typedef socklen_t SockLen;
#define NO_SOCK (-1)
#endif

// A packet is "OMP", the version, a type, then:
//   HELLO    nonce id                    joiner, until WELCOME
//   WELCOME  nonce token player          host
//   REFUSED  nonce reason
//   STATE    token seq time echo ack there state     both, 30 a second; time and echo measure the ping
//   RELAY    token player seq state      host: what another joiner's STATE said
//   EVENTS   token first count events    both, until acknowledged; each with its player's number
//   ACK      token next                  the first event not had yet; every STATE says it too
//   BYE      token
//   AGAIN    token                       host: knock again, to get another number
//   PUNCH    nonce                       host, to a joiner's address: opens the host's router for him
// Numbers are big-endian. Only the addresses of known players are listened to, and the token keeps
// a packet from an earlier session out.
enum { VERSION = 24, HEADER = 5, STATE_HEAD = HEADER + 21, RELAY_HEAD = HEADER + 9, PACKET_MAX = 1200, EVENTS_HEAD = HEADER + 9,
       EVENT_SIZE = NET_EVENT_BYTES + 1, EVENTS_A_PACKET = 20, EVENT_ROOM = 256, LINKS = NET_PLAYERS - 1 };
_Static_assert(STATE_HEAD + NET_STATE_MAX <= PACKET_MAX && EVENTS_HEAD + EVENTS_A_PACKET * EVENT_SIZE <= PACKET_MAX, "packets stay under any path's MTU");
enum { P_HELLO = 1, P_WELCOME, P_REFUSED, P_STATE, P_BYE, P_EVENTS, P_ACK, P_RELAY, P_AGAIN, P_PUNCH };
enum { REFUSED_FULL = 1, REFUSED_VERSION };
enum { SEND_HZ = 30, HELLO_EVERY = 250, JOIN_FOR = 12000, JOIN_AFAR_FOR = 180000, PUNCH_EVERY = 150, PUNCH_FOR = 25000, PUNCHES = 6, GUESSES = 12, OTHERS = 32, REJOIN_FOR = 60000, SILENT_FOR = 10000, QUIET_FOR = 3000, EVENTS_EVERY = 100, STUN_EVERY = 500, STUN_TRIES = 6, STUN_AGAIN = 15000 };

// The way to another computer: the host has one for each joiner, a joiner the one to the host.
typedef struct {
  int player;                   // whose computer that is
  uint32_t id;                  // host: his
  struct sockaddr_in peer;
  bool open;                    // he was welcomed (host), or is being knocked at (joiner)
  bool up;                      // and is connected
  uint32_t nonce, token, seq_out, seq_in;
  bool heard;                   // a STATE came in this session
  uint64_t last_in;
  uint64_t sent;                // STATEs since send_from, which keeps the average at SEND_HZ
  uint64_t send_from;
  uint32_t peer_time;           // the newest STATE's time, echoed
  uint8_t out[EVENT_ROOM][EVENT_SIZE];                  // a ring
  uint32_t out_first;           // number of the oldest event not acknowledged, at out[out_at]
  int out_at, outs;
  uint32_t in_next;
  uint64_t events_due;
  uint64_t gone_at;             // when he was lost: his events are kept for a while
} Link;

static struct {
  Sock sock;
  bool open;
  NetInfo info;
  Link link[LINKS];
  uint32_t ids[NET_PLAYERS + 1], id;
  uint64_t now, began, hello_due;
  bool was_connected;
  PlayerState local, remote[NET_PLAYERS + 1];
  bool fresh[NET_PLAYERS + 1];
  uint32_t relay_seq;
  bool relay_heard;
  uint8_t in[EVENT_ROOM][EVENT_SIZE];                   // a ring
  int in_at, ins;
  uint64_t rng;
  struct { struct sockaddr_in at; uint8_t id[12]; int left; uint64_t due; NetAddress seen; } stun[NET_STUNS];
  int stuns;
  struct { struct sockaddr_in to; int step; uint32_t nonce; uint64_t until, due; } punch[PUNCHES];
  struct sockaddr_in other[OTHERS];     // joiner: where the host may be too
  int others;
} N = {.sock = NO_SOCK};

static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static uint32_t get32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

static uint32_t rnd(void) {     // splitmix64
  uint64_t z = N.rng += 0x9e3779b97f4a7c15u;
  z = (z ^ z >> 30) * 0xbf58476d1ce4e5b9u;
  z = (z ^ z >> 27) * 0x94d049bb133111ebu;
  return (uint32_t)((z ^ z >> 31) >> 32);
}

static bool sockets_ready(void) {
#ifdef _WIN32
  static bool ready;
  WSADATA d;
  if (!ready) ready = WSAStartup(MAKEWORD(2, 2), &d) == 0;
  return ready;
#else
  return true;
#endif
}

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
static bool same_addr(const struct sockaddr_in *a, const struct sockaddr_in *b) {
  return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port;
}

static bool open_socket(uint16_t port) {
  N.sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (N.sock == NO_SOCK) return false;
#ifdef _WIN32
  u_long on = 1;
  bool ok = ioctlsocket(N.sock, FIONBIO, &on) == 0;
  // without this, an "unreachable" reply to one packet makes the next recvfrom fail
  BOOL report = FALSE;
  DWORD n = 0;
  WSAIoctl(N.sock, SIO_UDP_CONNRESET, &report, sizeof report, NULL, 0, &n, NULL, NULL);
  // Windows lets a second program share a UDP port unless the first asked for it alone
  BOOL alone = TRUE;
  setsockopt(N.sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&alone, sizeof alone);
#else
  bool ok = fcntl(N.sock, F_SETFL, fcntl(N.sock, F_GETFL, 0) | O_NONBLOCK) == 0;
#endif
  struct sockaddr_in a = addr_of(INADDR_ANY, port);
  if (ok && bind(N.sock, (struct sockaddr *)&a, sizeof a) == 0) {
    SockLen n = sizeof a;
    N.info.local_port = getsockname(N.sock, (struct sockaddr *)&a, &n) == 0 ? ntohs(a.sin_port) : port;
    N.open = true;
    return true;
  }
  sock_close(N.sock);
  N.sock = NO_SOCK;
  return false;
}

// The address this computer uses towards the internet: which is its address on the LAN. Connecting
// a UDP socket sends nothing, it only picks the route.
static uint32_t lan_address(void) {
  Sock s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (s == NO_SOCK) return 0;
  struct sockaddr_in to = addr_of(0x08080808, 53), me;
  SockLen n = sizeof me;
  uint32_t ip = 0;
  if (connect(s, (struct sockaddr *)&to, sizeof to) == 0 && getsockname(s, (struct sockaddr *)&me, &n) == 0) ip = ntohl(me.sin_addr.s_addr);
  sock_close(s);
  return ip;
}

static void send_to(const struct sockaddr_in *to, const uint8_t *p, size_t n) {
  if (N.open) (void)sendto(N.sock, (const char *)p, (int)n, 0, (const struct sockaddr *)to, sizeof *to);
}

static size_t header(uint8_t *p, int type) {
  p[0] = 'O'; p[1] = 'M'; p[2] = 'P'; p[3] = VERSION; p[4] = (uint8_t)type;
  return HEADER;
}
static void send_words(const struct sockaddr_in *to, int type, uint32_t a, uint32_t b, int words) {
  uint8_t p[HEADER + 8];
  size_t n = header(p, type);
  put32(p + n, a);
  if (words > 1) put32(p + n + 4, b);
  send_to(to, p, n + 4 * (size_t)words);
}

size_t net_pack_state(const PlayerState *s, uint8_t out[NET_STATE_MAX]) {
  memset(out, 0, NET_STATE_BYTES);
  out[0] = (uint8_t)(s->in_game | s->solid << 1 | s->riding << 2 | s->seasons << 3 | s->link.visible << 4 | s->mount.visible << 5 | s->crossing << 6 | s->ready << 7);
  out[1] = s->group;
  out[2] = s->room;
  out[3] = (uint8_t)((s->direction & 3) | s->hero << 2);
  const PlayerSprite *sp[2] = {&s->link, &s->mount};
  for (int i = 0; i < 2; i++) {
    uint8_t *p = out + 4 + i * 8;
    p[0] = sp[i]->id; p[1] = sp[i]->frame; p[2] = sp[i]->oam_flags;
    p[3] = sp[i]->y; p[4] = sp[i]->x; p[5] = (uint8_t)sp[i]->z;
  }
  out[20] = s->dungeon;
  out[21] = s->triggers;
  put32(out + 23, s->run);
  memcpy(out + 27, s->name, sizeof s->name);
  out[35] = s->map;
  out[36] = s->map_room;
  out[37] = s->map_spot;
  int n = s->items < 0 ? 0 : s->items > NET_ITEM_SPRITES ? NET_ITEM_SPRITES : s->items;
  out[22] = (uint8_t)n;
  for (int i = 0; i < n; i++) {
    const ItemSprite *it = &s->item[i];
    uint8_t *p = out + NET_STATE_BYTES + i * NET_ITEM_BYTES;
    p[0] = (uint8_t)(it->y >> 8); p[1] = (uint8_t)it->y; p[2] = (uint8_t)(it->x >> 8); p[3] = (uint8_t)it->x; p[4] = it->attr;
    memcpy(p + 5, it->tile, 32);
  }
  return NET_STATE_BYTES + (size_t)n * NET_ITEM_BYTES;
}

bool net_unpack_state(const uint8_t *in, size_t size, PlayerState *s) {
  if (size < NET_STATE_BYTES || in[22] > NET_ITEM_SPRITES || size != NET_STATE_BYTES + (size_t)in[22] * NET_ITEM_BYTES) return false;
  memset(s, 0, sizeof *s);
  s->in_game = in[0] & 1;
  s->solid = in[0] >> 1 & 1;
  s->riding = in[0] >> 2 & 1;
  s->seasons = in[0] >> 3 & 1;
  s->crossing = in[0] >> 6 & 1;
  s->ready = in[0] >> 7 & 1;
  s->group = in[1];
  s->room = in[2];
  s->direction = in[3] & 3;
  s->hero = in[3] >> 2;
  PlayerSprite *sp[2] = {&s->link, &s->mount};
  for (int i = 0; i < 2; i++) {
    const uint8_t *p = in + 4 + i * 8;
    *sp[i] = (PlayerSprite){p[0], p[1], p[2], p[3], p[4], (int8_t)p[5], (in[0] >> (4 + i) & 1) != 0};
  }
  s->dungeon = in[20];
  s->triggers = in[21];
  s->items = in[22];
  s->run = get32(in + 23);
  memcpy(s->name, in + 27, sizeof s->name);
  s->map = in[35];
  s->map_room = in[36];
  s->map_spot = in[37];
  for (int i = 0; i < s->items; i++) {
    const uint8_t *p = in + NET_STATE_BYTES + i * NET_ITEM_BYTES;
    s->item[i].y = (int16_t)(p[0] << 8 | p[1]);
    s->item[i].x = (int16_t)(p[2] << 8 | p[3]);
    s->item[i].attr = p[4];
    memcpy(s->item[i].tile, p + 5, 32);
  }
  return true;
}

static bool hosting(void) { return N.info.player == 1; }

// Who is connected, and what that makes of the status.
static void look_around(void) {
  bool any = false;
  for (int i = 0; i < LINKS; i++) {
    Link *l = &N.link[i];
    any |= l->up;
    if (hosting()) N.info.there[l->player] = l->up;
    if (!l->up && l->player) N.info.ping_ms[l->player] = -1;
  }
  if (hosting()) N.info.status = any ? NET_CONNECTED : NET_HOSTING;
  else if (!any) memset(N.info.there, 0, sizeof N.info.there);
  for (int p = 1; p <= NET_PLAYERS; p++) if (!N.info.there[p]) N.fresh[p] = false;
}

// The numbers start over with each session; events on the way to a player who was cut off stay.
static void session_reset(Link *l) {
  l->out_first = l->in_next = 1;
  l->events_due = 0;
  l->seq_out = l->seq_in = 0;
  l->heard = false;
  l->peer_time = 0;
  l->sent = 0;
  l->send_from = l->last_in = N.now;
}

static void send_state(Link *l) {
  uint8_t p[STATE_HEAD + NET_STATE_MAX];
  size_t n = header(p, P_STATE);
  put32(p + n, l->token);
  put32(p + n + 4, ++l->seq_out);
  put32(p + n + 8, (uint32_t)N.now);
  // plus how long it has been here, so the ping is the network's alone
  put32(p + n + 12, l->peer_time ? l->peer_time + (uint32_t)(N.now - l->last_in) : 0);
  put32(p + n + 16, l->in_next);
  p[n + 20] = 0;
  for (int k = 1; k <= NET_PLAYERS; k++) if (N.info.there[k]) p[n + 20] |= (uint8_t)(1u << k);
  send_to(&l->peer, p, STATE_HEAD + net_pack_state(&N.local, p + STATE_HEAD));
}

static void send_events(Link *l) {
  uint8_t p[PACKET_MAX];
  size_t n = header(p, P_EVENTS);
  int count = l->outs < EVENTS_A_PACKET ? l->outs : EVENTS_A_PACKET;
  put32(p + n, l->token);
  put32(p + n + 4, l->out_first);
  p[n + 8] = (uint8_t)count;
  for (int i = 0; i < count; i++) memcpy(p + EVENTS_HEAD + i * EVENT_SIZE, l->out[(l->out_at + i) % EVENT_ROOM], EVENT_SIZE);
  send_to(&l->peer, p, EVENTS_HEAD + (size_t)count * EVENT_SIZE);
}

static void acknowledged(Link *l, uint32_t next) {
  uint32_t n = next - l->out_first;
  if (!n || n > (uint32_t)l->outs) return;
  l->out_first = next;
  l->out_at = (l->out_at + (int)n) % EVENT_ROOM;
  l->outs -= (int)n;
  l->events_due = 0;             // the rest at once
}

// Events for this player are kept: he is here, or was a moment ago.
static bool wanted(const Link *l) { return l->up || (l->gone_at && N.now - l->gone_at < REJOIN_FOR); }

// For all but the player it came from (Link *not). False, and nothing done, when one of them has to
// catch up first; who is cut off does not hold the others up.
static bool queue_event(const uint8_t e[EVENT_SIZE], const Link *not) {
  bool any = false;
  for (int i = 0; i < LINKS; i++) {
    Link *l = &N.link[i];
    if (l == not || !wanted(l)) continue;
    if (l->outs == EVENT_ROOM) {
      if (l->up) return false;
      l->outs = 0;
      l->gone_at = 0;
      continue;
    }
    any = true;
  }
  if (!any) return false;
  for (int i = 0; i < LINKS; i++) {
    Link *l = &N.link[i];
    if (l == not || !wanted(l)) continue;
    memcpy(l->out[(l->out_at + l->outs++) % EVENT_ROOM], e, EVENT_SIZE);
    if (l->outs <= EVENTS_A_PACKET) l->events_due = 0;
  }
  return true;
}

static void fail(const char *why) {
  if (N.open) { sock_close(N.sock); N.sock = NO_SOCK; N.open = false; }
  memset(N.link, 0, sizeof N.link);
  N.ins = 0;
  look_around();
  N.info.player = 0;
  N.info.status = NET_FAILED;
  snprintf(N.info.error, sizeof N.info.error, "%s", why);
}

static void info_reset(void) {
  memset(&N.info, 0, sizeof N.info);
  for (int p = 0; p <= NET_PLAYERS; p++) N.info.ping_ms[p] = -1;
}

static void begin(uint64_t seed) {
  net_close();
  N.rng = seed ^ (uint64_t)(uintptr_t)&seed;
  N.now = N.began = 0;
  N.was_connected = false;
}

bool net_host(uint16_t port, uint64_t seed, int players) {
  begin(seed);
  if (!sockets_ready()) { fail("Das Netzwerk ist nicht verfügbar"); return false; }
  bool ok = false;
  if (port) ok = open_socket(port);
  else for (port = NET_DEFAULT_PORT; port < NET_DEFAULT_PORT + 10 && !(ok = open_socket(port)); port++) {}
  if (!ok) { fail("Der Port ist belegt. Beende erst den anderen Host"); return false; }
  N.info.status = NET_HOSTING;
  N.info.player = 1;
  N.info.port = port;
  N.info.lan_ip = lan_address();
  for (int i = 0; i < LINKS; i++) N.link[i].player = i + 2;
  net_set_players(players);
  return true;
}

bool net_join(uint32_t ip, uint16_t port, uint64_t seed, uint32_t id) {
  begin(seed);
  if (!sockets_ready() || !open_socket(0)) { fail("Das Netzwerk ist nicht verfügbar"); return false; }
  Link *l = &N.link[0];
  l->player = 1;
  l->peer = addr_of(ip, port);
  l->open = true;
  l->nonce = rnd();
  N.id = id;
  N.hello_due = 0;
  N.info.status = NET_JOINING;
  N.info.port = port;
  N.info.lan_ip = lan_address();
  return true;
}

static void say_bye(const Link *l) {
  if (l->open && l->token) for (int i = 0; i < 3; i++) send_words(&l->peer, P_BYE, l->token, 0, 1);
}

void net_close(void) {
  if (N.open) {
    for (int i = 0; i < LINKS; i++) say_bye(&N.link[i]);
    sock_close(N.sock);
  }
  N.sock = NO_SOCK;
  N.open = false;
  memset(N.link, 0, sizeof N.link);
  memset(N.fresh, 0, sizeof N.fresh);
  N.ins = 0;
  N.stuns = N.others = 0;
  memset(N.punch, 0, sizeof N.punch);
  info_reset();
}

static int punch_slot(const struct sockaddr_in *to) {
  int at = 0;
  for (int i = 0; i < PUNCHES; i++) {
    if (same_addr(&N.punch[i].to, to)) return i;
    if (N.punch[i].until < N.punch[at].until) at = i;
  }
  return at;
}

// A player is gone. The host's place for him stays free; who joined keeps knocking for a while.
static void lost(Link *l, bool said_bye) {
  l->gone_at = said_bye ? 0 : N.now;
  if (hosting() && !said_bye) {         // he keeps knocking: his router and ours may have to be opened anew
    int at = punch_slot(&l->peer);
    N.punch[at].to = l->peer;
    N.punch[at].step = 0;
    N.punch[at].nonce = 0;
    N.punch[at].until = N.now + REJOIN_FOR;
    N.punch[at].due = 0;
  }
  if (said_bye) l->outs = 0;
  l->token = 0;
  l->up = false;
  session_reset(l);
  if (hosting()) { l->open = false; look_around(); }
  else if (said_bye) fail("Der Host hat das Spiel beendet");
  else {
    l->nonce = rnd();
    N.began = N.now;
    N.hello_due = N.now;
    N.info.status = NET_JOINING;
    look_around();
  }
}

void net_set_players(int players) {
  if (!hosting()) return;
  N.info.players = players < 2 ? 2 : players > NET_PLAYERS ? NET_PLAYERS : players;
  for (int i = 0; i < LINKS; i++) {
    Link *l = &N.link[i];
    if (l->player <= N.info.players || !l->open) continue;
    say_bye(l);
    lost(l, true);
  }
}

void net_set_ids(const uint32_t ids[NET_PLAYERS + 1]) {
  memcpy(N.ids, ids, sizeof N.ids);
  for (int i = 0; i < LINKS && hosting(); i++) {
    Link *l = &N.link[i];
    if (!l->open) continue;
    bool known = false;
    for (int p = 2; p <= NET_PLAYERS; p++) known |= N.ids[p] == l->id;
    if (N.ids[l->player] == l->id) continue;
    if (!known && !N.ids[l->player]) { N.ids[l->player] = l->id; continue; }
    if (l->token) for (int k = 0; k < 3; k++) send_words(&l->peer, P_AGAIN, l->token, 0, 1);
    lost(l, true);
  }
}
const uint32_t *net_ids(void) { return N.ids; }

// What the answers say about the routers, once both servers had their chance.
static void judge_nat(void) {
  const NetAddress *a = &N.stun[0].seen, *b = &N.stun[1].seen;
  const NetAddress *any = a->ip ? a : b;
  if (any->ip) { N.info.public_ip = any->ip; N.info.public_port = any->port; }
  if (a->ip && b->ip) {
    N.info.port_step = (int)b->port - a->port;
    if (a->port != b->port || a->ip != b->ip) {
      N.info.nat = NAT_SYMMETRIC;
      N.info.public_port = b->port;     // the newest: guesses start here
    } else N.info.nat = any->ip == N.info.lan_ip && any->port == N.info.local_port ? NAT_NONE : NAT_CONE;
  } else if (!N.stun[0].left && (N.stuns < 2 || !N.stun[1].left)) N.info.nat = any->ip ? NAT_UNKNOWN : NAT_BLOCKED;
}

static bool stun_answer(const struct sockaddr_in *from, const uint8_t *p, size_t n) {
  int k = 0;
  while (k < N.stuns && !same_addr(from, &N.stun[k].at)) k++;
  if (k == N.stuns) return false;
  if (n < 20 || p[0] != 1 || p[1] != 1 || get32(p + 4) != 0x2112a442u || memcmp(p + 8, N.stun[k].id, 12)) return true;
  size_t end = 20 + ((size_t)p[2] << 8 | p[3]);
  if (end > n) end = n;
  for (size_t i = 20; i + 4 <= end;) {
    unsigned type = p[i] << 8 | p[i + 1], len = p[i + 2] << 8 | p[i + 3];
    if (i + 4 + len > end) break;
    if (type == 0x0020 && len >= 8 && p[i + 5] == 1) {         // XOR-MAPPED-ADDRESS, IPv4
      N.stun[k].seen = (NetAddress){get32(p + i + 8) ^ 0x2112a442u, (uint16_t)((p[i + 6] << 8 | p[i + 7]) ^ 0x2112)};
      N.stun[k].left = 0;
      N.stun[k].due = N.now + STUN_AGAIN;
      judge_nat();
      break;
    }
    i += 4 + ((len + 3) & ~3u);
  }
  return true;
}

static void stun_tick(void) {
  for (int k = 0; k < N.stuns; k++) {
    if (N.now < N.stun[k].due) continue;
    // answered, or no use: asked once more after a while, which also keeps the routers from closing the port
    bool again = !N.stun[k].left;
    if (again && k && N.info.status == NET_CONNECTED && !hosting()) { N.stun[k].due = N.now + STUN_AGAIN; continue; }
    uint8_t q[20] = {0, 1, 0, 0};
    put32(q + 4, 0x2112a442u);
    memcpy(q + 8, N.stun[k].id, 12);
    send_to(&N.stun[k].at, q, sizeof q);
    if (!again) N.stun[k].left--;
    N.stun[k].due = N.now + (N.stun[k].left ? STUN_EVERY : again ? STUN_AGAIN : STUN_EVERY * 2);
    if (!N.stun[k].left) judge_nat();
  }
}

enum { ALIVE_FOR = 500 };                // ms: a game that runs says something 30 times a second

// Which place someone new gets: his own from before, else one nobody has had, else any that is free.
// NULL: none; *wait: his own may be free in a moment, when the game he left without a word is given up.
static Link *place_for(uint32_t id, bool *wait) {
  Link *unused = NULL, *empty = NULL, *his = NULL;
  bool silent = false;
  *wait = false;
  for (int i = 0; i < LINKS; i++) {
    Link *l = &N.link[i];
    if (l->player > N.info.players) continue;
    if (id && N.ids[l->player] == id) {
      // two games on one computer have the same id, so one that is alive keeps its place
      if (!l->open || N.now - l->last_in > QUIET_FOR) { if (!his) his = l; }
      else { *wait = true; silent |= l->up && N.now - l->last_in > ALIVE_FOR; }
    }
    if (l->open) continue;
    if (!N.ids[l->player] && !unused) unused = l;
    if (!empty) empty = l;
  }
  // the place he left without a word is not given up yet: he waits for it, or he would be somebody else in the same run
  return his ? his : silent ? NULL : unused ? unused : empty;
}

static void host_hello(const struct sockaddr_in *from, uint32_t nonce, uint32_t id) {
  Link *l = NULL;
  for (int i = 0; i < LINKS; i++) if (N.link[i].open && same_addr(from, &N.link[i].peer)) l = &N.link[i];
  // the same knock by another way: whichever his STATE takes is his
  for (int i = 0; i < LINKS && !l; i++) if (N.link[i].open && !N.link[i].up && N.link[i].id == id && N.link[i].nonce == nonce) { l = &N.link[i]; l->peer = *from; }
  if (!l || nonce != l->nonce) {                                // someone new, or the same one again
    bool wait = false;
    if (!l) l = place_for(id, &wait);
    if (!l) { if (!wait) send_words(from, P_REFUSED, nonce, REFUSED_FULL, 2); return; }
    if (N.ids[l->player] != id) l->outs = 0;                    // not his
    N.ids[l->player] = l->id = id;
    l->peer = *from;
    l->open = true;
    l->up = false;                                              // until the first STATE
    l->nonce = nonce;
    while (!(l->token = rnd())) {}
    session_reset(l);
    look_around();
  }
  uint8_t p[HEADER + 9];
  size_t n = header(p, P_WELCOME);
  put32(p + n, l->nonce);
  put32(p + n + 4, l->token);
  p[n + 8] = (uint8_t)l->player;
  send_to(from, p, sizeof p);
}

static void arrived(int player, const PlayerState *s) {
  N.remote[player] = *s;
  N.fresh[player] = true;
}

static void receive(const struct sockaddr_in *from, const uint8_t *p, size_t n) {
  if (stun_answer(from, p, n)) return;
  if (n < HEADER + 4 || p[0] != 'O' || p[1] != 'M' || p[2] != 'P') return;
  int type = p[4];
  const uint8_t *b = p + HEADER;
  uint32_t first = get32(b);
  Link *l = NULL;
  for (int i = 0; i < LINKS; i++) if (N.link[i].open && same_addr(from, &N.link[i].peer)) l = &N.link[i];
  // a joiner is answered from wherever the host's router puts it: the nonce tells whose it is
  bool to_us = N.info.status == NET_JOINING && !hosting() && (type == P_WELCOME || type == P_REFUSED || type == P_PUNCH) && first == N.link[0].nonce;
  if (to_us) l = &N.link[0];
  if (p[3] != VERSION) {
    if (hosting() && type == P_HELLO) send_words(from, P_REFUSED, first, REFUSED_VERSION, 2);
    else if (N.info.status == NET_JOINING && l) fail("Der andere Spieler hat eine andere Version des Spiels");
    return;
  }
  size_t len = n - HEADER;
  if (type == P_HELLO) { if (hosting() && len >= 8) host_hello(from, first, get32(b + 4)); return; }
  if (!l) return;
  switch (type) {
  case P_PUNCH:
    if (to_us) { l->peer = *from; send_words(from, P_HELLO, l->nonce, N.id, 2); }
    return;
  case P_WELCOME:
    if (N.info.status != NET_JOINING || len < 9 || first != l->nonce || !get32(b + 4) || b[8] < 2 || b[8] > NET_PLAYERS) return;
    l->peer = *from;
    l->token = get32(b + 4);
    session_reset(l);
    l->up = true;
    N.info.player = b[8];
    N.info.there[1] = true;
    N.relay_heard = false;
    N.info.status = NET_CONNECTED;
    N.was_connected = true;
    send_state(l);
    return;
  case P_REFUSED:
    if (N.info.status == NET_JOINING && len >= 8 && first == l->nonce)
      fail(get32(b + 4) == REFUSED_FULL ? "Das Spiel ist voll" : "Der andere Spieler hat eine andere Version des Spiels");
    return;
  case P_BYE:
    if (l->token && first == l->token) lost(l, true);
    return;
  case P_AGAIN:
    if (!hosting() && l->token && first == l->token) lost(l, false);
    return;
  case P_STATE: {
    PlayerState got;
    if (n < STATE_HEAD || !l->token || first != l->token || !net_unpack_state(p + STATE_HEAD, n - STATE_HEAD, &got)) return;
    acknowledged(l, get32(b + 16));
    uint32_t seq = get32(b + 4), echo = get32(b + 12);
    if (l->heard && (int32_t)(seq - l->seq_in) <= 0) return;    // late or doubled
    l->heard = true;
    l->seq_in = seq;
    l->last_in = N.now;
    l->peer_time = get32(b + 8);
    int *ping = &N.info.ping_ms[l->player];
    if (echo) {
      int ms = (int)((uint32_t)N.now - echo);
      if (ms >= 0 && ms < 5000) *ping = *ping < 0 ? ms : (*ping * 7 + ms + 4) / 8;
    }
    if (hosting()) {
      if (!l->up) { l->up = true; look_around(); }
      uint8_t r[RELAY_HEAD + NET_STATE_MAX];
      size_t k = header(r, P_RELAY), size = n - STATE_HEAD;
      r[k + 4] = (uint8_t)l->player;
      put32(r + k + 5, seq);
      memcpy(r + RELAY_HEAD, p + STATE_HEAD, size);
      for (int i = 0; i < LINKS; i++) if (&N.link[i] != l && N.link[i].up) { put32(r + k, N.link[i].token); send_to(&N.link[i].peer, r, RELAY_HEAD + size); }
    } else {
      for (int k = 1; k <= NET_PLAYERS; k++) {
        bool there = k == 1 || (k != N.info.player && b[20] >> k & 1);
        if (there != N.info.there[k]) { N.fresh[k] = false; N.relay_heard = false; }
        N.info.there[k] = there;
      }
    }
    arrived(l->player, &got);
    return;
  }
  case P_RELAY: {
    PlayerState got;
    if (hosting() || n < RELAY_HEAD || !l->token || first != l->token || b[4] < 2 || b[4] > NET_PLAYERS || b[4] == N.info.player ||
        !N.info.there[b[4]] || !net_unpack_state(p + RELAY_HEAD, n - RELAY_HEAD, &got)) return;
    uint32_t seq = get32(b + 5);
    int32_t ahead = (int32_t)(seq - N.relay_seq);
    if (N.relay_heard && ahead <= 0 && ahead > -SEND_HZ * 5) return;    // far behind: he connected anew
    N.relay_heard = true;
    N.relay_seq = seq;
    arrived(b[4], &got);
    return;
  }
  case P_EVENTS: {
    if (n < EVENTS_HEAD || !l->token || first != l->token || n != EVENTS_HEAD + (size_t)b[8] * EVENT_SIZE) return;
    uint32_t at = get32(b + 4);
    for (int i = 0; i < b[8] && N.ins < EVENT_ROOM; i++) {
      if (at + (uint32_t)i != l->in_next) continue;
      uint8_t e[EVENT_SIZE];
      memcpy(e, p + EVENTS_HEAD + i * EVENT_SIZE, EVENT_SIZE);
      if (hosting()) {
        e[0] = (uint8_t)l->player;
        bool others = false;
        for (int k = 0; k < LINKS; k++) others |= &N.link[k] != l && N.link[k].up;
        if (!queue_event(e, l) && others) break;                // the third player has to catch up first
      }
      l->in_next++;
      if (e[0] < 1 || e[0] > NET_PLAYERS) continue;
      memcpy(N.in[(N.in_at + N.ins++) % EVENT_ROOM], e, EVENT_SIZE);
    }
    send_words(&l->peer, P_ACK, l->token, l->in_next, 2);
    return;
  }
  case P_ACK:
    if (len >= 8 && l->token && first == l->token) acknowledged(l, get32(b + 4));
    return;
  }
}

static void link_tick(Link *l) {
  uint64_t now = N.now;
  if (l->token && now - l->last_in > SILENT_FOR) { lost(l, false); return; }
  if (!l->up) {
    if (l->outs && !wanted(l)) l->outs = 0;
    return;
  }
  uint64_t due = (now - l->send_from) * SEND_HZ / 1000;
  if (due > l->sent) {
    if (due - l->sent > 3) l->sent = due;       // after a stall send one, not all that were missed
    else l->sent++;
    send_state(l);
  }
  if (l->outs && now >= l->events_due) {
    int ping = N.info.ping_ms[l->player];
    send_events(l);
    l->events_due = now + (uint64_t)(ping * 2 > EVENTS_EVERY ? ping * 2 : EVENTS_EVERY);
  }
}

void net_tick(uint64_t now) {
  if (!N.open) return;
  if (!N.now) { N.began = now; for (int i = 0; i < LINKS; i++) N.link[i].last_in = N.link[i].send_from = now; }
  N.now = now;
  uint8_t p[PACKET_MAX];
  for (int i = 0; i < 128 && N.open; i++) {
    struct sockaddr_in from;
    SockLen fl = sizeof from;
    int n = (int)recvfrom(N.sock, (char *)p, sizeof p, 0, (struct sockaddr *)&from, &fl);
    if (n < 0) break;
    receive(&from, p, (size_t)n);
  }
  if (!N.open) return;
  if (N.info.status == NET_JOINING) {
    bool afar = !net_private(ntohl(N.link[0].peer.sin_addr.s_addr));
    if (now - N.began > (uint64_t)(N.was_connected ? REJOIN_FOR : afar ? JOIN_AFAR_FOR : JOIN_FOR)) {
      fail(N.was_connected ? "Die Verbindung ist abgebrochen" : "Keine Antwort. Prüfe den Code und die Firewall des Hosts");
      return;
    }
    if (now >= N.hello_due) {
      send_words(&N.link[0].peer, P_HELLO, N.link[0].nonce, N.id, 2);
      for (int i = 0; i < N.others; i++) if (!same_addr(&N.other[i], &N.link[0].peer)) send_words(&N.other[i], P_HELLO, N.link[0].nonce, N.id, 2);
      N.hello_due = now + HELLO_EVERY;
    }
  }
  for (int i = 0; i < LINKS && N.open; i++) link_tick(&N.link[i]);
  if (!N.open) return;
  for (int i = 0; i < PUNCHES; i++) {
    if (now >= N.punch[i].until || now < N.punch[i].due) continue;
    N.punch[i].due = now + PUNCH_EVERY;
    uint32_t ip = ntohl(N.punch[i].to.sin_addr.s_addr);
    int port = ntohs(N.punch[i].to.sin_port), step = N.punch[i].step;
    for (int k = 0; k <= (step ? GUESSES : 0); k++) {
      int at = port + k * step;
      if (at < 1 || at > 65535) break;
      struct sockaddr_in to = addr_of(ip, (uint16_t)at);
      send_words(&to, P_PUNCH, N.punch[i].nonce, 0, 1);
    }
  }
  stun_tick();
}

bool net_private(uint32_t ip) {
  return !ip || ip >> 24 == 10 || ip >> 24 == 127 || ip >> 20 == 0xac1 || ip >> 16 == 0xc0a8 || ip >> 22 == 0x191 || ip >> 16 == 0xa9fe || ip >> 3 == 0xc0000000u >> 3;
}

// Steps too wide are no pattern to go on with.
static int sane_step(int step) { return step > 64 || step < -64 ? 0 : step; }

void net_punch(NetAddress to, int step, uint32_t nonce) {
  if (!hosting() || !N.open || !to.ip || !to.port) return;
  struct sockaddr_in a = addr_of(to.ip, to.port);
  int at = punch_slot(&a);
  N.punch[at].to = a;
  N.punch[at].step = sane_step(step);
  N.punch[at].nonce = nonce;
  N.punch[at].until = N.now + PUNCH_FOR;
  N.punch[at].due = 0;
}

void net_also(NetAddress at, int step) {
  if (hosting() || !N.open || !at.ip || !at.port) return;
  step = sane_step(step);
  for (int k = 0; k <= (step ? GUESSES : 0); k++) {
    int port = at.port + k * step;
    if (port < 1 || port > 65535) break;
    struct sockaddr_in a = addr_of(at.ip, (uint16_t)port);
    bool had = false;
    for (int i = 0; i < N.others; i++) had |= same_addr(&N.other[i], &a);
    if (!had && N.others < OTHERS) N.other[N.others++] = a;
  }
}

uint32_t net_nonce(void) { return N.info.status == NET_JOINING ? N.link[0].nonce : 0; }
void net_give_up(const char *why) { if (N.info.status == NET_JOINING) fail(why); }

void net_set_local(const PlayerState *s) { N.local = *s; }

bool net_take_remote(PlayerState *out, int *player) {
  for (int p = 1; p <= NET_PLAYERS; p++) {
    if (!N.fresh[p]) continue;
    *out = N.remote[p];
    *player = p;
    N.fresh[p] = false;
    return true;
  }
  return false;
}

bool net_send_event(const uint8_t e[NET_EVENT_BYTES]) {
  uint8_t full[EVENT_SIZE];
  full[0] = (uint8_t)N.info.player;
  memcpy(full + 1, e, NET_EVENT_BYTES);
  return N.open && queue_event(full, NULL);
}

bool net_peek_event(uint8_t e[NET_EVENT_BYTES]) {
  if (N.ins) memcpy(e, N.in[N.in_at] + 1, NET_EVENT_BYTES);
  return N.ins > 0;
}

bool net_take_event(uint8_t e[NET_EVENT_BYTES], int *from) {
  if (!net_peek_event(e)) return false;
  if (from) *from = N.in[N.in_at][0];
  N.in_at = (N.in_at + 1) % EVENT_ROOM;
  N.ins--;
  return true;
}

const NetInfo *net_info(void) { return &N.info; }

bool net_resolve(const char *name, uint32_t *ip) {
  if (!sockets_ready()) return false;
  struct addrinfo want, *got = NULL;
  memset(&want, 0, sizeof want);
  want.ai_family = AF_INET;
  want.ai_socktype = SOCK_DGRAM;
  if (getaddrinfo(name, NULL, &want, &got) != 0 || !got) return false;
  *ip = ntohl(((struct sockaddr_in *)(void *)got->ai_addr)->sin_addr.s_addr);
  freeaddrinfo(got);
  return true;
}

void net_ask_public(const NetAddress servers[], int n) {
  if (!N.open) return;
  N.stuns = n < NET_STUNS ? n : NET_STUNS;
  memset(N.stun, 0, sizeof N.stun);
  for (int k = 0; k < N.stuns; k++) {
    N.stun[k].at = addr_of(servers[k].ip, servers[k].port);
    for (int i = 0; i < 3; i++) put32(N.stun[k].id + i * 4, rnd());
    N.stun[k].left = STUN_TRIES;
  }
}
