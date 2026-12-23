// A present that comes twice, after a broken connection, is given once (src/game/coop_share.c).
#include "../src/game/coop_share.c"
#include <assert.h>

int main(void) {
  gPlayer = 1;
  uint8_t e[NET_EVENT_BYTES] = {E_GIFT, 1, GIVE_RUPEES, 100, 0, 7, 1};
  coop_share_event(e, 2);
  coop_share_event(e, 2);
  assert(waiting == 1 && presents[0].n == 100);
  coop_share_event(e, 3);               // another player's
  e[5] = 9;
  coop_share_event(e, 2);               // and one more
  assert(waiting == 3);
  e[1] = 2;
  coop_share_event(e, 2);               // not for us
  assert(waiting == 3);
  puts("coop_share ok");
  return 0;
}
