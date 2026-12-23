#include "platform/meeting.h"
#include "sync/http.h"
#include "sync/sha256.h"
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { JOINING = 1, HOSTING = 2, NOTE = 24, SALT = 8, TAG = 16, INBOX = 8, CODE = 24 };
enum { ADDRESS_WAIT = 4000, ASK_AGAIN = 15000, LOOK_EVERY = 2000 };

// ---- a note: salt, the bytes under a key stream, and a tag, in hex ----

static void plain_code(const char *code, char out[CODE]) {      // the letters alone, as dashes do not count
  int n = 0;
  for (; *code && n < CODE - 1; code++) if (*code != '-') out[n++] = *code;
  out[n] = 0;
}

static void digest(const char *what, const char *code, const uint8_t *more, size_t size, uint8_t out[32]) {
  char c[CODE];
  uint8_t b[128];
  plain_code(code, c);
  int n = snprintf((char *)b, sizeof b, "oracles-meeting-1 %s %s ", what, c);
  if (size > sizeof b - (size_t)n) size = sizeof b - (size_t)n;
  if (size) memcpy(b + n, more, size);
  sha256(b, (size_t)n + size, out);
}

static void w32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (24 - 8 * i)); }
static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

void meeting_seal(const char *code, uint64_t salt, const MeetingNote *n, char out[MEETING_TEXT]) {
  uint8_t b[SALT + NOTE + TAG] = {0}, stream[32], tag[32];
  uint8_t *p = b + SALT;
  w32(b, (uint32_t)(salt >> 32));
  w32(b + 4, (uint32_t)salt);
  p[0] = n->kind;
  p[1] = n->nat;
  w32(p + 2, n->nonce);
  w32(p + 6, n->out.ip);
  p[10] = (uint8_t)(n->out.port >> 8); p[11] = (uint8_t)n->out.port;
  w32(p + 12, n->lan.ip);
  p[16] = (uint8_t)(n->lan.port >> 8); p[17] = (uint8_t)n->lan.port;
  w32(p + 18, (uint32_t)n->step);
  digest("stream", code, b, SALT, stream);
  for (int i = 0; i < NOTE; i++) p[i] ^= stream[i];
  digest("tag", code, b, SALT + NOTE, tag);
  memcpy(p + NOTE, tag, TAG);
  for (size_t i = 0; i < sizeof b; i++) snprintf(out + i * 2, 3, "%02x", b[i]);
}

bool meeting_open(const char *code, const char *text, MeetingNote *n) {
  uint8_t b[SALT + NOTE + TAG], stream[32], tag[32];
  uint8_t *p = b + SALT;
  if (strspn(text, "0123456789abcdef") != sizeof b * 2) return false;
  for (size_t i = 0; i < sizeof b; i++) { char two[3] = {text[i * 2], text[i * 2 + 1], 0}; b[i] = (uint8_t)strtoul(two, NULL, 16); }
  digest("tag", code, b, SALT + NOTE, tag);
  if (memcmp(p + NOTE, tag, TAG)) return false;
  digest("stream", code, b, SALT, stream);
  for (int i = 0; i < NOTE; i++) p[i] ^= stream[i];
  memset(n, 0, sizeof *n);
  n->kind = p[0];
  n->nat = p[1] <= NAT_BLOCKED ? p[1] : NAT_UNKNOWN;
  n->nonce = r32(p + 2);
  n->out = (NetAddress){r32(p + 6), (uint16_t)(p[10] << 8 | p[11])};
  n->lan = (NetAddress){r32(p + 12), (uint16_t)(p[16] << 8 | p[17])};
  n->step = (int32_t)r32(p + 18);
  return true;
}

// ---- shared between the game's thread and the one at the board ----

static struct {
  SDL_Mutex *lock;
  uint32_t turn;                // a thread whose turn is over leaves
  bool host, reached, failed;
  char code[CODE];
  MeetingNote ours;             // where we are now
  MeetingNote in[INBOX];        // read, not yet acted on
  int ins;
} M;
static Meeting now_at;

static const char *board(void) {
  const char *s = SDL_getenv("ORACLES_MEETING");
  return s && *s ? s : "https://ntfy.sh";
}

static void topic(const char *code, uint32_t nonce, char *url, size_t size) {
  uint8_t d[32], more[4];
  char hex[33];
  w32(more, nonce);
  digest("topic", code, more, 4, d);
  for (int i = 0; i < 16; i++) snprintf(hex + i * 2, 3, "%02x", d[i]);
  snprintf(url, size, "%s/oracles-%s", board(), hex);
}

static bool my_turn(uint32_t turn) {
  SDL_LockMutex(M.lock);
  bool mine = M.turn == turn;
  SDL_UnlockMutex(M.lock);
  return mine;
}
static MeetingNote ours_now(void) {
  SDL_LockMutex(M.lock);
  MeetingNote n = M.ours;
  SDL_UnlockMutex(M.lock);
  return n;
}
static void board_is(uint32_t turn, bool there) {
  SDL_LockMutex(M.lock);
  if (M.turn == turn) { if (there) { M.reached = true; M.failed = false; } else M.failed = true; }
  SDL_UnlockMutex(M.lock);
}
static void pass_on(uint32_t turn, const MeetingNote *n) {
  SDL_LockMutex(M.lock);
  if (M.turn == turn && M.ins < INBOX) M.in[M.ins++] = *n;
  SDL_UnlockMutex(M.lock);
}

static bool leave_note(const char *code, uint32_t to, const MeetingNote *n) {
  char url[256], text[MEETING_TEXT];
  HttpResponse res;
  topic(code, to, url, sizeof url);
  meeting_seal(code, SDL_GetPerformanceCounter() ^ (uint64_t)SDL_rand_bits() << 32, n, text);
  bool ok = http_request("POST", url, "Content-Type: text/plain\nFirebase: no\n", (const uint8_t *)text, strlen(text), &res) && res.status == 200;
  if (!ok) fprintf(stderr, "multiplayer: the message board does not take a note (%d %s)\n", res.status, res.error);
  http_response_free(&res);
  return ok;
}

typedef struct { uint32_t turn; char code[CODE]; } Errand;

// The host: a line from the board. He answers at once and has his game send towards the one who asks.
static bool host_line(void *ctx, const char *line) {
  const Errand *e = ctx;
  if (!my_turn(e->turn)) return false;
  board_is(e->turn, true);
  MeetingNote n;
  if (!meeting_open(e->code, line, &n) || n.kind != JOINING) return true;
  static struct { uint32_t nonce; uint64_t at; } last;
  uint64_t now = SDL_GetTicks();
  if (last.nonce == n.nonce && now - last.at < 5000) return true;       // read twice, after a break
  last.nonce = n.nonce;
  last.at = now;
  pass_on(e->turn, &n);
  MeetingNote us = ours_now();
  us.kind = HOSTING;
  us.nonce = n.nonce;
  leave_note(e->code, n.nonce, &us);
  return true;
}

static int SDLCALL host_thread(void *arg) {
  Errand *e = arg;
  char url[256];
  topic(e->code, 0, url, sizeof url);
  size_t at = strlen(url);
  snprintf(url + at, sizeof url - at, "/raw?since=30s");
  for (int wait = 3000; my_turn(e->turn);) {
    uint64_t began = SDL_GetTicks();
    if (!http_stream(url, host_line, e)) { board_is(e->turn, false); fprintf(stderr, "multiplayer: the message board cannot be reached\n"); }
    wait = SDL_GetTicks() - began > 20000 ? 1000 : wait < 30000 ? wait * 2 : 30000;
    for (int t = 0; t < wait && my_turn(e->turn); t += 100) SDL_Delay(100);
  }
  SDL_free(e);
  return 0;
}

static int SDLCALL join_thread(void *arg) {
  Errand *e = arg;
  char url[256];
  // his own address first, if it comes soon
  for (int t = 0; t < ADDRESS_WAIT && my_turn(e->turn) && ours_now().nat == NAT_UNKNOWN; t += 50) SDL_Delay(50);
  uint64_t asked = 0;
  while (my_turn(e->turn)) {
    MeetingNote us = ours_now();
    us.kind = JOINING;
    uint64_t now = SDL_GetTicks();
    if (!asked || now - asked > ASK_AGAIN) {
      asked = now;
      board_is(e->turn, leave_note(e->code, 0, &us));
    }
    for (int t = 0; t < LOOK_EVERY && my_turn(e->turn); t += 100) SDL_Delay(100);
    if (!my_turn(e->turn)) break;
    HttpResponse res;
    topic(e->code, us.nonce, url, sizeof url);
    size_t at = strlen(url);
    snprintf(url + at, sizeof url - at, "/raw?poll=1&since=2m");
    if (http_request("GET", url, NULL, NULL, 0, &res) && res.status == 200 && res.body) {
      MeetingNote n, newest = {0};
      for (char *p = (char *)res.body; *p;) {
        char *eol = strchr(p, '\n');
        if (eol) *eol = 0;
        if (meeting_open(e->code, p, &n) && n.kind == HOSTING && n.nonce == us.nonce) newest = n;
        if (!eol) break;
        p = eol + 1;
      }
      if (newest.kind) pass_on(e->turn, &newest);
    }
    http_response_free(&res);
  }
  SDL_free(e);
  return 0;
}

const Meeting *meeting(void) { return &now_at; }

static void stage(MeetStage s, uint64_t now) {
  if (now_at.stage == s) return;
  now_at.stage = s;
  now_at.since = now;
}

void meeting_tick(const char *code, uint64_t now) {
  const NetInfo *n = net_info();
  bool host = n->player == 1;
  if (!M.lock && !(M.lock = SDL_CreateMutex())) return;
  SDL_LockMutex(M.lock);
  M.ours = (MeetingNote){.nat = (uint8_t)n->nat, .nonce = net_nonce(), .out = {n->public_ip, n->public_port}, .lan = {n->lan_ip, n->local_port}, .step = n->nat == NAT_SYMMETRIC ? n->port_step : 0};
  bool start = false;
  if (strcmp(code, M.code) || (code[0] && host != M.host)) {
    M.turn++;
    M.ins = 0;
    M.reached = M.failed = false;
    M.host = host;
    snprintf(M.code, sizeof M.code, "%s", code);
    now_at = (Meeting){.stage = MEET_OFF, .since = now};
    start = code[0] != 0;
  }
  MeetingNote in[INBOX];
  int ins = M.ins;
  memcpy(in, M.in, sizeof in);
  M.ins = 0;
  uint32_t turn = M.turn;
  bool reached = M.reached, failed = M.failed;
  SDL_UnlockMutex(M.lock);
  if (start) {
    stage(MEET_ASKING, now);
    Errand *e = http_available() ? SDL_malloc(sizeof *e) : NULL;
    SDL_Thread *th = NULL;
    if (e) {
      e->turn = turn;
      snprintf(e->code, sizeof e->code, "%s", code);
      th = SDL_CreateThread(host ? host_thread : join_thread, "meeting", e);
      if (th) SDL_DetachThread(th); else SDL_free(e);
    }
    if (!th) { SDL_LockMutex(M.lock); M.failed = failed = true; SDL_UnlockMutex(M.lock); }
  }
  if (!code[0]) return;
  if (now_at.stage != MEET_ANSWERED) stage(failed ? MEET_NO_BOARD : reached ? MEET_WAITING : MEET_ASKING, now);
  for (int i = 0; i < ins; i++) {
    bool same_home = in[i].out.ip && in[i].out.ip == n->public_ip && in[i].lan.ip;
    now_at.heard = true;
    now_at.other_nat = (NatKind)in[i].nat;
    if (host) {
      net_punch(in[i].out, in[i].step, in[i].nonce);
      if (same_home) net_punch(in[i].lan, 0, in[i].nonce);
    } else {
      net_also(in[i].out, in[i].step);
      if (same_home) net_also(in[i].lan, 0);
      stage(MEET_ANSWERED, now);
    }
  }
}
