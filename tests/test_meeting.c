// The notes a host and a joiner leave each other (platform/meeting.h): only who has the code can read or write one.
#include "unit.h"
#include "platform/meeting.h"
#include <string.h>

static void notes_come_back(void) {
  MeetingNote n = {2, NAT_CONE, 0xdeadbeef, {0xcb00710a, 7777}, {0xc0a80105, 50000}, -3}, m;
  char text[MEETING_TEXT];
  meeting_seal("SC07-22PK", 42, &n, text);
  ASSERT(strlen(text) < MEETING_TEXT);
  ASSERT(meeting_open("SC0722PK", text, &m));
  ASSERT(m.kind == 2 && m.nat == NAT_CONE && m.nonce == 0xdeadbeef && m.out.ip == n.out.ip && m.out.port == 7777 && m.lan.ip == n.lan.ip && m.lan.port == 50000 && m.step == -3);
}

static void others_are_turned_away(void) {
  MeetingNote n = {1, NAT_CONE, 1, {2, 3}, {4, 5}, 6}, m;
  char text[MEETING_TEXT];
  meeting_seal("SC07-22PK", 7, &n, text);
  ASSERT(!meeting_open("SC07-22PM", text, &m));
  for (size_t i = 0; i < strlen(text); i++) {
    char was = text[i];
    text[i] = was == '0' ? '1' : '0';
    ASSERT(!meeting_open("SC07-22PK", text, &m));
    text[i] = was;
  }
  ASSERT(!meeting_open("SC07-22PK", "", &m) && !meeting_open("SC07-22PK", "hello", &m));
}

int main(void) {
  RUN(notes_come_back);
  RUN(others_are_turned_away);
  return 0;
}
