// What log.txt leaves out, so it can be passed on.
#include "platform/log.h"
#include "unit.h"
#include <string.h>

static const char *clean(const char *line) {
  static char out[400];
  log_clean(line, "C:\\Users\\Flo\\AppData\\oracles\\", "C:\\Users\\Flo\\", out, sizeof out);
  return out;
}

static void addresses_and_codes_go(void) {
  ASSERT(!strcmp(clean("multiplayer: joining 192.168.0.5:7777"), "multiplayer: joining <Adresse>:7777"));
  ASSERT(!strcmp(clean("lobby code R000-40NX (same network)"), "lobby code <Code> (same network)"));
  ASSERT(!strcmp(clean("could not write C:\\Users\\Flo\\AppData\\oracles\\ages\\sram.sav"), "could not write <Daten>/ages\\sram.sav"));
  ASSERT(!strcmp(clean("cannot read C:\\Users\\Flo\\Downloads\\a.gbc"), "cannot read <Benutzer>/Downloads\\a.gbc"));
}

static void the_rest_stays(void) {
  ASSERT(!strcmp(clean("Oracles 1.0.0, frame 12.5, 1.2.3"), "Oracles 1.0.0, frame 12.5, 1.2.3"));
  char out[30];
  log_clean("a line that is much longer than what there is room for", "", "", out, sizeof out);
  ASSERT(strlen(out) < sizeof out);
}

int main(void) {
  RUN(addresses_and_codes_go);
  RUN(the_rest_stays);
  return 0;
}
