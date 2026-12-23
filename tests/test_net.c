// Lobby codes, the state packet and, with a process for each player, three players meeting (net/).
#include "unit.h"
#include "net/net.h"
#ifndef _WIN32
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#endif

static void codes_come_back(void) {
  static const uint32_t ips[] = {0xc0a80005, 0x7f000001, 0x01000000, 0xffffffff, 0x0a00002a, 0x5bcc1207};
  static const uint16_t ports[] = {NET_DEFAULT_PORT, 7778, 1, 65535, 27015};
  for (size_t i = 0; i < sizeof ips / sizeof *ips; i++)
    for (size_t k = 0; k < sizeof ports / sizeof *ports; k++) {
      char code[LOBBY_CODE_SIZE];
      uint32_t ip = 0;
      uint16_t port = 0;
      lobby_encode(ips[i], ports[k], code);
      ASSERT_EQ(strlen(code), k ? 14 : 9);
      ASSERT(lobby_decode(code, &ip, &port));
      ASSERT(ip == ips[i] && port == ports[k]);
    }
}

static void codes_are_read_as_people_type_them(void) {
  char code[LOBBY_CODE_SIZE], typed[40];
  uint32_t ip;
  uint16_t port;
  int n = 0;
  lobby_encode(0xc0a80101, NET_DEFAULT_PORT, code);
  for (const char *p = code; *p; p++) if (*p != '-') { typed[n++] = *p == '0' ? 'o' : *p == '1' ? 'l' : (char)(*p >= 'A' ? *p + 32 : *p); typed[n++] = ' '; }
  typed[n] = 0;
  ASSERT(lobby_decode(typed, &ip, &port) && ip == 0xc0a80101 && port == NET_DEFAULT_PORT);
}

static void typos_are_caught(void) {
  static const char letters[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
  char code[LOBBY_CODE_SIZE];
  uint32_t ip;
  uint16_t port;
  int tried = 0, missed = 0;
  lobby_encode(0xc0a80117, NET_DEFAULT_PORT, code);
  for (int i = 0; code[i]; i++) {
    char was = code[i];
    if (was == '-') continue;
    for (const char *l = letters; *l; l++) if (*l != was) { code[i] = *l; tried++; missed += lobby_decode(code, &ip, &port); }
    code[i] = was;
  }
  ASSERT(missed * 100 <= tried * 3);
  ASSERT(!lobby_decode("", &ip, &port) && !lobby_decode("ABCD", &ip, &port) && !lobby_decode("ABCD-EFGH-JKMN-PQRS", &ip, &port) && !lobby_decode("!!!!-!!!!", &ip, &port));
}

static void addresses_work_too(void) {
  uint32_t ip;
  uint16_t port;
  ASSERT(lobby_parse("127.0.0.1", &ip, &port) && ip == 0x7f000001 && port == NET_DEFAULT_PORT);
  ASSERT(lobby_parse(" 192.168.0.5:7780\n", &ip, &port) && ip == 0xc0a80005 && port == 7780);
  ASSERT(!lobby_parse("192.168.0.256", &ip, &port) && !lobby_parse("1.2.3.4:0", &ip, &port) && !lobby_parse("1.2.3.4:70000", &ip, &port) &&
         !lobby_parse("1.2.3.4x", &ip, &port) && !lobby_parse("1.2.3.4:", &ip, &port));
}

static void a_state_survives_the_packet(void) {
  PlayerState s = {true, true, true, true, true, true, 5, 0xa7, 3, 4, 0x25, 0x8d, 0x13, 0xdeadbeef, "Sabin", 10, 9, {1, 0x54, 8, 120, 88, -7, true}, {0x0b, 4, 9, 130, 90, 0, true}, .items = 2, .item = {{-5, 260, 0x21, {1}}, {90, -3, 0x4a, {[31] = 7}}}}, t;
  uint8_t b[NET_STATE_MAX];
  size_t n = net_pack_state(&s, b);
  ASSERT_EQ(n, NET_STATE_BYTES + 2 * NET_ITEM_BYTES);
  ASSERT(!net_unpack_state(b, n - 1, &t) && !net_unpack_state(b, 3, &t));
  ASSERT(net_unpack_state(b, n, &t));
  ASSERT(!memcmp(t.name, "Sabin", 5) && t.ready && t.crossing);
  ASSERT(t.run == 0xdeadbeef && t.dungeon == 4 && t.map == 0x25 && t.map_room == 0x8d && t.map_spot == 0x13 && t.triggers == 9 && t.items == 2);
  ASSERT(t.item[0].y == -5 && t.item[0].x == 260 && t.item[0].attr == 0x21 && t.item[0].tile[0] == 1 && t.item[1].x == -3 && t.item[1].tile[31] == 7);
  ASSERT(t.in_game && t.solid && t.riding && t.seasons && t.group == 5 && t.room == 0xa7 && t.direction == 3);
  ASSERT(t.link.id == 1 && t.link.frame == 0x54 && t.link.oam_flags == 8 && t.link.y == 120 && t.link.x == 88 && t.link.z == -7 && t.link.visible);
  ASSERT(t.mount.id == 0x0b && t.mount.frame == 4 && t.mount.visible);
  b[22] = 200;
  ASSERT(!net_unpack_state(b, n, &t));
}

#ifndef _WIN32
static uint64_t ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
}

enum { EACH = 400 };
// One player: sends EACH events, and has to get the others' in order with their numbers, and to see
// both others' states. Player 3 leaves in between and has to get his number again.
static int play(int who, uint16_t port, int players) {
  static const uint32_t ids[] = {0, 1, 22, 33};
  int sent = 0, got[NET_PLAYERS + 1] = {0}, seen = 0, number = who;
  bool rejoined = who != 3;
  uint64_t began = ms(), done_at = 0, all_at = 0;
  if (who == 1 ? !net_host(port, 5, players) : !net_join(0x7f000001, port, (uint64_t)who, ids[who])) return 2;
  while (ms() - began < 15000) {
    net_tick(ms());
    const NetInfo *n = net_info();
    if (n->status == NET_FAILED) return 3;
    if (n->player) number = n->player;
    PlayerState s = {.in_game = true, .room = (uint8_t)n->player}, r;
    int from;
    net_set_local(&s);
    while (net_take_remote(&r, &from)) if (r.room == from && from != n->player) seen |= 1 << from;
    bool all = true;
    for (int p = 1; p <= players; p++) all &= p == n->player || n->there[p];
    uint8_t e[NET_EVENT_BYTES] = {7, (uint8_t)sent, (uint8_t)(sent >> 8)};
    while (all && sent < EACH && net_send_event(e)) { sent++; e[1] = (uint8_t)sent; e[2] = (uint8_t)(sent >> 8); }
    while (net_take_event(e, &from)) {
      if (from < 1 || from > players || from == n->player || e[0] != 7 || (e[1] | e[2] << 8) != got[from]) return 4;
      got[from]++;
    }
    int total = 0;
    for (int p = 1; p <= players; p++) total += got[p];
    if (sent == EACH && total == EACH * (players - 1) && !all_at) all_at = ms();
    // Half a second later: who leaves takes along what the others have not got yet.
    if (all_at && ms() - all_at > 500 && !rejoined && !done_at) {
      done_at = ms();
      if (!net_join(0x7f000001, port, 99, ids[who])) return 5;  // says goodbye, and comes back
      number = 0;
      seen = 0;
      rejoined = true;
    }
    if (sent == EACH && total == EACH * (players - 1) && rejoined && number && seen == (((1 << (players + 1)) - 2) & ~(1 << number))) {
      if (!done_at) done_at = ms();
      if (ms() - done_at > 2500) { if (who == 1) while (ms() - began < 8000) { net_tick(ms()); usleep(2000); } net_close(); return number == who ? 0 : 6; }
    }
    usleep(2000);
  }
  return 1;
}

static void three_players_meet(void) {
  uint16_t port = (uint16_t)(20000 + getpid() % 20000);
  pid_t pid[4];
  for (int who = 1; who <= 3; who++) {
    fflush(NULL);
    if (!(pid[who] = fork())) _exit(play(who, port, 3));
    usleep(300000);             // in turn, so the numbers are known
  }
  for (int who = 1; who <= 3; who++) {
    int status = 0;
    waitpid(pid[who], &status, 0);
    if (!WIFEXITED(status) || WEXITSTATUS(status)) printf("  player %d: %d\n", who, WEXITSTATUS(status));
    ASSERT(WIFEXITED(status) && !WEXITSTATUS(status));
  }
}
#endif

int main(void) {
#ifndef _WIN32
  RUN(three_players_meet);
#endif
  RUN(codes_come_back);
  RUN(codes_are_read_as_people_type_them);
  RUN(typos_are_caught);
  RUN(addresses_work_too);
  RUN(a_state_survives_the_packet);
  return 0;
}
