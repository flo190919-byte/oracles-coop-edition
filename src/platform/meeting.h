#pragma once
// How a host and a joiner in different homes learn each other's address, so both can send first and their routers let
// the other in (net_punch). The host waits at a public message board (ntfy.sh, or ORACLES_MEETING=<url>) under a name
// worked out from the lobby code; the joiner leaves his address there and gets the host's newest one back. What is written there
// is encrypted with a key from the code, and nothing of the game goes that way. Without the board the players can do
// the same by hand: the joiner's own code, typed in by the host.
#include "net/net.h"

typedef enum { MEET_OFF, MEET_ASKING, MEET_WAITING, MEET_ANSWERED, MEET_NO_BOARD } MeetStage;
typedef struct {
  MeetStage stage;              // ASKING: getting ready; WAITING: host: listening, joiner: his address is there
  bool heard;                   // from the other side, in this attempt
  NatKind other_nat;
  uint64_t since;               // when the stage began
} Meeting;

// Every tick, on the game's thread. code: the lobby code it is all about; "" ends it. The host's code stays the same while he
// waits, also when his address changes.
void meeting_tick(const char *code, uint64_t now);
const Meeting *meeting(void);

// For tests: a message as it is written, and read back. out: MEETING_TEXT characters.
#define MEETING_TEXT 129
typedef struct { uint8_t kind, nat; uint32_t nonce; NetAddress out, lan; int step; } MeetingNote;
void meeting_seal(const char *code, uint64_t salt, const MeetingNote *n, char out[MEETING_TEXT]);
bool meeting_open(const char *code, const char *text, MeetingNote *n);
