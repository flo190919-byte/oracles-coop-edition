# Development

How the port is built, how it is checked against the original games, and the tools used to work on
it. For playing, see the [README](README.md).

## Ground rules

- **Never commit game data or anything derived from it**: no ROMs, no extracted assets, no save
  files. `.gitignore` covers `roms/` entirely. Addresses, symbol names and cycle counts are fine.
- The apps ship no ROM code: `oracles-native` zeroes the code bytes of the ROM it caches, and the
  `native_binary` test is the gate — the native library must link no interpreter (no `cpu.c` object)
  and no native executable may contain the Nintendo logo, the 48 bytes at `$104` that are identical
  in both games and so cannot be data the engine keeps on purpose.
- Keep the apps dependency-free beyond SDL3 — the released builds are single self-contained
  files. Vendored source in `third_party/` is fine (it links in); a system library is not.
- The project is **GPLv3** (`LICENSE`), because it vendors xBRZ (GPLv3) in `third_party/xbrz/`; hqx
  in `third_party/hqx/` is LGPL 2.1. C++ is enabled for xBRZ and the scaler wrapper; everything else
  is C. The MinGW build links the C++ runtime statically, so the Windows app stays one file.
- Keep the local changes to vendored code few, and write each one down in that folder's `README.md`.

## Requirements

- Linux, macOS (Xcode Command Line Tools) or Windows (MSYS2). This edition is built and tried on Linux, for Linux and Windows
- CMake 3.25+ and Ninja
- SDL3 (Homebrew, or fetched automatically on first configure)
- Python 3
- Only to build the disassembly's symbol files, which a change of the game does not need: wla-dx, pyyaml and pypng. On a Mac:

```bash
brew install cmake ninja sdl3 wla-dx
pip3 install pyyaml pypng
```

Recent Python installs (Homebrew's included) refuse `pip3 install` into the system interpreter with
an `externally-managed-environment` error. Either install the two packages for just your user, which
is enough for the build to find them:

```bash
pip3 install --user --break-system-packages pyyaml pypng
```

or keep them out of your Python entirely with a virtualenv, which has to stay active for the
`make -C ref/oracles-disasm` steps below:

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install pyyaml pypng
```

## Getting started

```bash
git clone https://github.com/flo190919-byte/oracles-coop-edition.git
cd oracles-coop-edition
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DORACLES_SDL_VENDORED=ON
cmake --build build --target oracles-native
./build/oracles-native
```

That is all a change of the game needs: no ROM is read while building, and the program asks for yours when it starts.
Where to look first: `src/game/rando.c` (randomizer), `src/game/coop*.c` and `src/net/net.c` (multiplayer), `src/game/rush.c` (boss rush),
`src/platform/app.c` (hub, menus, the frame) and [Up to three players](#up-to-three-players) below for each part. New files in `src/game/` are found by
running `cmake` again. Before you pass a change on: `python3 tools/lint_game.py`, and the tests of the edition, none of which needs a ROM:

```bash
cmake --build build
ctest --test-dir build -R '^(net|rando|heroes|coop_boss|coop_pvp|coop_share|coop_world|app_input|hud|ui)$'
```

Whoever changes what goes over the network raises `VERSION` in `src/net/net.c`, so that old and new games refuse each other instead of drifting apart.

This repository leaves out some things of [the original project](https://github.com/kirby-letsgo/oracles-decomp) that the sections below speak of:
`tas/` (recorded inputs), `android/`, `.github/` (its CI) and the submodule `ref/oracles-disasm`. Take them from there if you need them. The
disassembly is only used to generate files that are already here, and to read the original routines:

```bash
git clone https://github.com/Drenn1/oracles-disasm.git ref/oracles-disasm
make -C ref/oracles-disasm ages CPUS=4
make -C ref/oracles-disasm seasons CPUS=4
```

Put the ROMs and the CGB boot ROM in `roms/` (git-ignored). The tests read these paths directly, so
they need the loose `.gbc` files even though the apps also accept archives:

| File | SHA1 |
|---|---|
| `roms/Legend of Zelda, The - Oracle of Ages (USA, Australia).gbc` | `880374fb978b18af4aa529e2e32f7ffb4d7dd2f4` |
| `roms/Legend of Zelda, The - Oracle of Seasons (USA, Australia).gbc` | `ba1268290fb2b1b70505d2d7b5825fc8a4816a4b` |
| `roms/cgb_boot.bin` | the Game Boy Color boot ROM |
| `roms/Legend of Zelda, The - Oracle of Ages (Europe) (En,Fr,De,Es,It).gbc` (optional, `test_eu`) | `9f2dff3c46406839f839a8d535353dfc1e3e8670` |
| `roms/Legend of Zelda, The - Oracle of Seasons (Europe) (En,Fr,De,Es,It).gbc` (optional, `test_eu`) | `360b9408e569ba826212eac1ebea1b09573cb48c` |

## Build

```bash
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build
```

`-DORACLES_SDL=OFF` builds only the headless tools. `-DORACLES_SDL_VENDORED=ON` builds SDL 3.4.16
from source and links it statically (release builds do this); otherwise an installed SDL3 is used
when there is one.

Linux (Debian/Ubuntu; other distros need the same libraries): `tools/linux_deps.sh` installs the
compiler, CMake, Ninja and SDL's build dependencies, then build as above with
`-DORACLES_SDL_VENDORED=ON` (distributions rarely ship SDL3 yet).

Windows (64-bit) is cross-compiled with MinGW-w64 (`brew install mingw-w64` or `apt install
mingw-w64`); the result is a single `Oracles.exe` that needs only system DLLs. Wine runs the tests.

```bash
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake -DORACLES_SDL_VENDORED=ON
cmake --build build-win
wine build-win/test_native_tas.exe
```

The `release` target makes `Release/`, the folder to pass on: the stripped app (no console window), any DLLs it needs
that are not part of Windows, the licenses and a note for players. On Windows itself (MSYS2 UCRT64):

```bash
cmake -S . -B build -G Ninja -DORACLES_SDL_VENDORED=ON
cmake --build build --target release
```

Homebrew's mingw-w64 is posix-thread-model and links winpthreads implicitly; apt's, which CI
installs, is win32-model and does not. So a symbol that only winpthreads provides (`clock_gettime`,
as `clock_gettime64`) links here and fails there, and compiling each file with `-c` never sees it at
all, since the symbol only has to exist at link time. The `windows-cross` ci job builds with the
stricter toolchain on every branch push. Locally, intersect the undefined symbols in the archives
with what libwinpthread defines -- toolchain-independent, needs no SDL and no exe, and prints
nothing when nothing depends on winpthreads:

```bash
cmake -S . -B build-win -G Ninja -DORACLES_SDL=OFF -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake
cmake --build build-win
WP=$(x86_64-w64-mingw32-gcc -print-file-name=libwinpthread.a)
nm -g build-win/*.a | awk '$1=="U"{print $2}' | sort -u > /tmp/undef
nm -g "$WP" | awk '$2=="T"{print $3}' | sort -u > /tmp/wp
comm -12 /tmp/undef /tmp/wp
```

That configure takes a second (no vendored SDL to fetch or build), the archives about two minutes
cold and under one second to rebuild one of them after an edit.

## The two apps

Same game, two frontends:

- **`oracles-native`** — the real port, and what ships. No CPU emulator. On first launch it reads a
  ROM (argument, or the main menu's Add ROM row), checks its SHA1 against the two known games,
  builds the cycle table from the original bytes, zeroes the code bytes and writes the result to the
  per-user cache; later launches load the cache and never see the ROM again.

  ```bash
  ./build/oracles-native "roms/Legend of Zelda, The - Oracle of Seasons (USA, Australia).gbc"
  ```

  It accepts the ROM loose or inside a `.zip`/`.gz` (`src/platform/archive.c`, which carries its own
  inflate so no compression library is needed). Detection is by magic bytes, not extension. `.7z`
  is refused with a message rather than supported, since it would mean carrying an LZMA decoder.

- **`oracles`** — the development app: runs the ROM on our emulator core with the C routines hooked
  in, so it can boot the real boot ROM, record playthroughs and fall back to the original code. It
  takes a **loose ROM only**.

  ```bash
  ./build/oracles "roms/Legend of Zelda, The - Oracle of Ages (USA, Australia).gbc" roms/cgb_boot.bin
  ```

  Esc is Start as well; Cmd+S / Cmd+R (Ctrl+S / Ctrl+R off a Mac) save and load one state next to the ROM, F12 takes a
  screenshot, and the game's battery RAM is kept next to the ROM as `.sav`.

Useful flags on `oracles-native`:

```
oracles-native [ROM] [--game ages|seasons] [--file 1-3 | --state auto|1-4 | --latest] [--cache DIR] [--frames N]
```

`--file N` boots straight into save file N, `--state auto|1-4` restores a state, and `--latest`
selects the newest save/state in the chosen ROM's folder. `--cache DIR` uses another cache folder
(handy for testing a first launch), and `--frames N` exits after N frames. Tests drive the app under
`SDL_VIDEO_DRIVER=dummy` with `ORACLES_TEST_KEYS` for scripted input and `ORACLES_SHOT="tick:path.png"`
for screenshots. `ORACLES_TOUCH=1 ./build/oracles-native` shows the phone's touch controls on the
desktop, with the mouse as a finger, and `ORACLES_TEST_HAPTICS=1` prints `haptic` to stderr for
each tick a phone would vibrate.

## Up to three players

`--host [--players 2-3] [--port N]` waits for the others and prints the lobby code; `--join CODE` (or an
address) goes to that game. The pause menu (Esc; on a gamepad L + R + Start, or Back held) does both in
the app, as F6 does; codes and seeds can be picked letter by letter without a keyboard. `src/net/` is the UDP connection and the codes: who
joins talks to the host only, which passes states and events on. Each install has a number of its own
(`setup.txt`), and the host keeps a list of them (`players.txt`, for each set of saves), so whoever comes
back is the same player again. `src/game/coop.c` reads our Link and pushes them apart, `src/wide/partner.c`
draws the others into the finished picture from the ROM's own graphics, and the items in use (sword,
bombs, seeds...) from the pixels their game sends along. Player 1 is green, 2 red and 3 blue, on every
screen. Each player runs a whole game: enemies, bosses and story are not shared. While the game scrolls to another room it has the new
room's number and still the old one's coordinates; a state says so (`crossing`), and nobody is drawn until both are settled (`coop_shown`).

A state also says where that player's game would show him on its map screens (`map_place`), and `src/wide/mapmarks.c` draws it there
while a map is open: on the land's map also for who is in a dungeon, at its entrance (`rando_entrance`). Who has no place on
the map that is open is named in a line instead.

`src/game/coop_world.c` shares what the world remembers. It compares the room flags, keys and room
tiles of one frame with the next, and sends what changed as an event that `src/net/` repeats until
the others have it: one-time finds (chests, standing items) with their treasure, key doors and
other dungeon room flags, dungeon switches, overworld levers. Floor buttons are held down for all who
are in the room, so they go with the position packets. `coop_world_event` takes each one off the network at once, so nobody's absence holds up the rest. An event for the other game waits until
that game runs. Essences, trade items, the Maku seed, the flute and upgrades belong to story scenes,
so everyone gets their own. Changing a packet means raising the version in `net.c`.

Started without arguments the app shows its start page (`run_start` in `app.c`): go on with the last randomizer run or the
usual saves, set up a new game, join a lobby, the name, and the launcher behind "Spielstände & Einstellungen".
This hub, the setup and the multiplayer page are drawn by `src/gui/hub.c` (a framed board over the two games' title
screens: `titles_load` runs each installed ROM up to its title once, `src/game/title.c`, and keeps `title.rgb` beside it; without a ROM its half is a gradient); `multi_refresh` fills its rows, each with a
line and a column for the arrows. `gui_set_hub` gives the launcher's older pages the same look while no game runs. With more
than one player the host first opens the lobby and nothing is sent about the game until he starts (`start.open` in
`multiplayer_tick`); `PlayerState.ready` is a guest's switch. A ROM on the command line is added and the hub opens.
`ORACLES_TEST_PICK` is the file a test picks.
What is held is kept in one place for all loops (`held_event`, `held_check` in `app.c`) and compared with SDL's state of the devices before each frame;
Link's direction is worked out from that, of the device used last (`test_app_input`). Controllers are opened in `pads_open`, at the start, when SDL announces one and every two seconds.
In all menus a press counts once within 180 ms (`nav_press`), whichever device it comes from, and what was pressed for one page does nothing on the next; tests
with `ORACLES_TEST_KEYS` go without that unless `ORACLES_TEST_NAV` is set.
`--continue` goes straight on with what was played last, `--launcher` opens the launcher. `src/game/portal.c` is Nayru (Ages) or Din (Seasons) in Vasu's shop, who takes Link
to the other game and speaks the game's language, as F5 does from anywhere. The name in the save file goes along: it replaces the one
in the other world, and a world without a save gets a new file with it (`world_create` in `app.c`). It is
also sent with the position (`coop_name`), and kept in `names.txt` for when its player is away. A name typed on the start
page or in the lobby (up to 8 letters, `name.txt`) is what the others see instead; nobody joins or hosts without one.
The rooms they stand in are the table `spots` in `portal.c` (Nayru also in Lynna City of the past). The Harp in Holodrum and the Rod in
Labrynna, held as cross-items, end in the same question (`portal_ask`), in the game's language.

`src/game/heroes.c`: who the player goes about as. For the game he stays Link. While somebody else is chosen, the renderer leaves out the
sprites with Link's tiles (`gb_hides_link`, `link_tile`), and `hero_draw` in `src/wide/partner.c` puts the other's picture there: the place comes from
those sprites in the OAM, and what has a lower number there stays in front. `hero_wear` fits him to the picture Link has at the moment
(side and step, in the water, down a hole). `sources` says where each stands in the ROMs. His number travels with the state (`PlayerState.hero`);
the choice and what is unlocked are kept in `heroes.txt`. `tests/test_heroes.c`. Onox is shrunk to 16×16 as he is read (`shrink`).

`src/game/rival.c`: the last fight against Link, for whoever plays as an unlocked character. `updateEnemies` asks `rival_enemy` before each enemy. For Veran's last
form, General Onox and Ganon it lets the game's own code run before and after the fight, hidden, and does the fight itself. The enemy object keeps health and
collisions, so weapons, `coop_boss.c` and the story work as usual. Onox has a second form, which is left out: `seasons_end` does what follows it.
`rival_look` says how he looks, `rival_draw` in `src/wide/partner.c` draws him.

`src/game/doors.c`: doors of the dungeons that are locked on one side only. Whoever came through the open side can walk back out, and unlock
the door from inside its frame.

`src/game/coop_carry.c`: lifting and throwing another player's Link. The owner of the bracelet asks, the other one answers, follows him
while he is carried, and works out in his own room where the throw ends (a bomb's physics, last safe place).

`src/game/coop_hook.c`: the Switch Hook on another player's Link. The one hit checks that he can stand where the owner is, goes
there and answers with the place he left; only then does the owner go. The Long Hook pulls him in front of its
owner instead, over holes and water, up to a wall, and only to a place he can stand on.

`src/game/coop_share.c`: what players send each other on purpose (events `E_PING` and `E_GIFT`). A ping is drawn by `ping_draw` in the room
and by `map_marks_draw` on the maps. Rupees and appraised rings leave the giver when the event is sent; what the other has no room for, or
has already, comes back as a gift of its own.

`Pause > Items & Checkliste` (`checklist_fill`): the main items of both worlds from `progress_read`, what waits for a world from `rando_got`, and
the count of checks (`rando_checks`; without a run `rando_rooms` counts the rooms whose one-time thing is gone).

`src/platform/runs.c`: the randomizer runs that were begun, for the hub's list. Mode, players, options and seed are in the name of a run's
folder; `run.txt` in it (since 1.3.3) keeps the difficulty. `run_delete` only takes a folder whose name reads as a run's.
Before a new normal game `backup_previous` copies the old one into `backup_previous/` (ten are kept). Runs are not copied, they stay.
`src/platform/log.c` sends stderr to `log.txt` in the data folder, too, without lobby codes, addresses and the user's folder.

`VERSION` is the version the hub shows. `ORACLES_RELEASES` is empty here, so the app looks for no updates and offers no issue page;
set it to your repository to have both (with `ORACLES_VERSION`).

`src/game/finale.c`: whether Veran and Onox are beaten (`finale.txt` beside the saves, told to everybody whose worlds are shared).
When the other game's is, `wIsLinkedGame` is set as Link enters the last rooms, so Twinrova and Ganon follow.
Not before: a linked game has other shops, chests and scenes, which the randomizer's places do not know.

`src/game/texts.c` shows text boxes of our own: the app's copy of the ROM is one bank longer than the
cartridge, and `getTextAddress` looks there first. The European one is generated code (`src/game/eu/`): the
`texts_own` line in it, and the `looks_end` in `interactionInitGraphics`, have to go back in when it is generated again. The same copy is where the randomizer
changes prices and bosses (`rom_changes` in `rando.c`).

Between two homes nobody has to forward a port. `net.c` asks two STUN servers (`stun_lookup` in `app.c`) from the game's own
socket which address and port the routers give it, which also tells the kind of NAT, and asks again every 15 seconds so the port stays. The
host waits on a public message board, ntfy.sh, under a name derived from the lobby code (`src/platform/meeting.c`); the joiner
leaves his address there, gets the host's back, and both send to each other until the routers let them through (`net_punch`,
`net_also`). The notes are encrypted with a key from the code, and nothing of the game goes that way. Without the board the
joiner shows a code of his own for the host to type in. A symmetric NAT is only got through when its ports follow a
pattern; otherwise the menu says which side has it. `ORACLES_STUN=ip:port,ip:port` and `ORACLES_MEETING=http://...` replace the
servers, for tests with network namespaces.

While hosting, `src/net/upnp.c` asks the router to forward the port (AddPortMapping for an hour, renewed, deleted
at the end) from a thread, `router_thread` in `app.c`. It only talks to the device that answered, about itself.
When there is none, nothing is said and hosting goes on; the setup page can turn it off.

`src/game/difficulty.c`: what hits Link counts 1 to 4 times (`linkApplyDamage`), and fast enemies are updated once more in
four of nine frames (`updateEnemies`), never in scenes, texts or menus, or while one of them is still being set
up. The host's settings go to everybody with the run, but are not part of it.

`src/game/coop_pvp.c`: friendly fire. The host's switch goes to all (`SWITCH`); it is not part of the seed or the setup code, but a line of its
own in `setup.txt`. The attacker's game finds the hits of its own items and tells the victim (`HIT`), whose game decides and applies them.
Switched off, `calm` undoes at once what is still going on, and the host repeats the switch every few seconds. Rupees on the ground belong to the one who lost them: others ask for a piece (`CLAIM`), and his word (`TAKEN`) counts for everybody.
`tests/test_coop_pvp.c`. The Magnet Gloves on players are in `coop_carry.c` (`DRAW`, `LET`, `SHOVE`).

`src/game/coop_boss.c`: the players in a boss's room share its health. Everybody's game runs its own fight; the event `E_BOSS` tells
how much each has taken off, as a growing sum in parts of the whole, so a lost, late or doubled one changes nothing. What the game takes
off counts 1/1.75 with two in the room and 1/2.5 with three, and what is left of the whole is written back as the enemy's health. At
nothing it dies in every game. Bosses are the enemies `$01`-`$07` and `$70`-`$7f`; those with health `$7f` (Dodongo) and Smog are left alone.
Where the boss stands is not shared. `own_boss_bar_frame` measures a fight that is not shared for the same bar; `Difficulty.boss_bar` shows or
hides it. What a boss does after its last health (`done`) is left to the game. Merged Twinrova and Ramrock have a count of their own instead of health
(`step_count`), `fall` does what a boss needs to fall by another's blow, `form_of` and `only_a_part` say which objects are one life. `tests/test_coop_boss.c`.

`src/game/cross_items.c`: the things of one world used in the other. The game's own hand stays empty and `gCross` holds what is in it, so
no save ever has a thing its game does not know. `checkItemUsed` asks `cross_used`; the engine's parent and child item objects are used as
always, and where the other game's code would run (`parentItemUpdate`, `updateItems`, `updateItemPost`) `cross_parent`, `cross_item` and
`cross_item_post` do its work with the engine's routines. The weapons' pictures come from the other ROM (`cross_pictures`), those in the bag and the status bar from its item icons (`picture_in_hand`). The world
inventory is painted by `world_page.c` over the game's own bag page (`bag_page` in `app.c`), `cross_menu` is its hook in the item menu; what is in the hands is kept in the run's `cross.txt`. With `RANDO_CROSS` the logic lets either
world's Feather, Bracelet, Shovel or Boomerang do for both (`reachable`), never as the better version. The Seed Shooter (`shooter_parent`, `seed_flies`) is Labrynna's code
written out: the ROM of Seasons still has Link's poses and the shooter's animations. Its seeds have the subid `SHOT`; from the moment they go off or hit someone they are the game's own again.

Several copies on one computer need a folder each:

```bash
./build/oracles-native "roms/AGES.gbc" --cache p1 --host
./build/oracles-native "roms/AGES.gbc" --cache p2 --join 127.0.0.1
```

## Randomizer across both games

Pause > Randomizer-Setup: the mode, how many play, the world to begin in, the seed and what is mixed. The host sends all of it to
whoever joins (`rando_invite`), and their games change over by themselves. `src/game/rando.c` puts what
lies in Ages and Seasons in one pool: 317 places, once when one plays or all share their progress, and once
for each player in a multiworld. Each of four kinds (chests, dungeon items, gifts, bosses and essences) can
be left as it is.

Owl statues (`rando_owl`, part `$13`) and the hints for rupees both ask `rando_next_place`. It plays the logic with exactly what the players have
(`look_around`: finds by `found.txt`, what is not mixed by the room flags and treasures of the saves) and picks among the places within reach the one
whose thing opens the most new ones. `exact_text` makes the words, always from the table itself; `tests/test_rando.c` follows the hints through whole
seeds and compares each with `spoiler.txt`. An owl repeats its hint until the thing is found. The second reading is the game's own text. All of it is
kept in `hints.txt`: place, player, statue (255: bought).

`entrances.txt` lists the entrances somebody went through, a line `world dungeon` for each, and `E_DOORS` tells the others of a co-op run. `seed_trees`
fills the seed trees as their room is loaded and writes the season of the moment into the game's table, in the app's own copy of the ROM.

The menus speak German or English: `TR(german, english)` by `menu_english`, which follows the running game's language and is
kept in `language.txt`.

`rando_data.h` lists the places with a rank: how many of that world's key items, in the original order, are
needed to be sure to get there. When dungeon items are mixed, a place behind a locked door needs every small
key of its dungeon, so no key can be used up at the wrong door, and later places need the ends of the
dungeons before them. A table is only used when playing it through by these rules reaches every place
(`test_rando`). Seed and options alone decide it, so players exchange what they find, not the table.
Slates, quest and trade items, trees, the flute, the Ages boomerang and Seasons' flippers and, in runs without `RANDO_SWORDS`, first sword
stay where they are. An essence found elsewhere counts from when Link has been at the end of its own dungeon,
since the story takes the one for the other.

`RANDO_BAG` makes what both games know good for both worlds (`in_bag`): a find goes to the list of either world, each game gives it as its own next level, and
the logic adds up both worlds' finds (`carried`). `too_many` turns the copies nobody needs into rupees.

`RANDO_FLUTES` puts three flutes into the pool, in the place of three worthless chests, each good for both worlds. `src/game/flutes.c` keeps
the game's one flute (`wAnimalCompanion`, `wFluteIcon`) in line with them, ends the scenes that would give one, and changes the animal on
Select, not in the region whose ground goes by it (Nuun, Natzu). From `flute_from` on, places outside ask for any flute.
`RANDO_RULES` is set for every new run and stands for corrections of the table (the first dungeon of Ages: pots need the bracelet, the basement all keys);
runs begun before go on without it, so their table stays the same.

Entrances: `draw_entrances` puts the 16 main dungeons behind the 16 main entrances of both games. The story of
each game opens its entrances one after the other, so the order is drawn along with it, and there is always an
open entrance for the next dungeon; `work_out_needs` then asks for what the entrance takes and what
the inside takes. `rando_warp` changes the destination as the engine applies a warp. To the other game it
becomes a trip (`rando_trip`): Link is left in front of the entrance, or in Vasu's shop on the way back, and the
app changes games. The past of Ages' sixth dungeon keeps its own entrance; the side stairs of Seasons' second
lead where its main entrance does. Ages' seventh needs the Mermaid Suit to get in.

A new file of a run begins in front of Vasu's shop: `rando_new_game` leaves out the opening scenes and sets the
flags they leave behind, found by playing them and comparing the save data. A run begun without a sword
has `RANDO_SWORDS` (`rando_new_options`): the first sword of Seasons is then a place of its own, its chest in the Hero's Cave, that of
Ages takes the place of the rupees in the Fairies' Woods, and Impa has none to give; `rando_room_loaded` leaves out the one
bush between her forest and Lynna City then. In runs from 1.4.3-beta (without `RANDO_TOOLS`) every place but
three in Seasons asks for the sword of its world.

`RANDO_TOOLS` (since 1.4.4-beta, always along with `RANDO_SWORDS`) knows what makes up for a sword. `tools/swordless.py` asks the logic of
oracles-randomizer-ng for each place: with the items its rank wants and no sword, which others will do? The answers are in
`rando_swordless.h`, for the ways outside, inside each dungeon and against each boss, and `reachable` takes the sword or one of them.
Bombs count against ordinary enemies, as the games' own collision tables have them hurt as a sword does; a boomerang only stuns most, so it
counts for switches, and the better one for bushes. Bombs are placed like key items then, as long as there is room for them. A few
places around the start towns (`EARLY`) do not wait for what comes before them in the original order. Seeds and bombs run out, so `supplies`
has Vasu fill them up while Link has no sword: that keeps the ways open for good. Runs from before
1.4.3-beta (the betas came before 1.0.0) do not have the option and keep Impa's sword.

With a run on nothing that was found is lost for good (`lost` in `rando.c`): the Tokays of Crescent Island leave Link what he has (`tokay.c`), the
five who would hand it back have done so already (`holders`), and what a trade, a Like-like, the Strange Brothers or an older version took comes back
within half a second.

Leaving out a scene can leave its other half behind: one screen south of Impa's (0:7a) she calls for help and the game walks Link
up until her scene stops it (`impa_called`). `src/game/rescue.c` is the pause menu's way out for whatever is left: to
the start town by a warp, or, when the game does not come back to normal play, by its save file.

What is for sale looks like the mixed thing, for whichever world or player it is: `pictures.c` reads the pictures of both
games' treasures from their ROMs once, and `looks` in `rando.c` paints them into the object's own tiles. Where the object can do it by itself,
`looks.c` lets an object pass for another while it gets its picture, which is also how Nayru and Din are drawn.

With `RANDO_STORES` the shops' ordinary goods are places, too (hearts, shield, bombs, Syrup's potion, the rest of the Subrosian
market): the first one of each is the mixed thing, and after that `shelves` puts the game's own goods and prices back into the
app's copy of the ROM. These places are the last of each world's table and are not there at all without the option, so
runs from before it keep their tables and numbers.

With `RANDO_GASHA` the first five gasha nuts of each world are places, whichever spot they grow on, and hold
nothing anybody has to have.

Bosses change places within a game, and only those whose room is not part of the fight (`bosses`): the enemy
in the room's object list is replaced. What it takes to beat them is part of the needs. Mothula opens the way on
by itself in its own dungeon, which `moth_flags` does for the others.

A run has its saves in `randomizer/<seed>-<mode and options>` in the data folder, with a `spoiler.txt` (`spoiler.c`: settings,
entrances, bosses, prices, all places, and a way through step by step) and
`found.txt`: every place found, by anybody. Everybody sends his whole list to whoever connects, so things get
to players who were away. The save file counts how much of what is for its world it was given (two of its
unused bytes, $c5ba). While a run is on, items do not travel with Link between the games. `coop_world.c`
goes on when progress is shared and rests in a multiworld.

## Verification

```bash
ctest --test-dir build                           # unit suites, TAS prefixes, whole native runs
TAS_FRAMES=321712 ctest --test-dir build -R tas   # both whole movies with hooks too
```

Tests that need a ROM skip (exit 77) when `roms/` is empty, so a fresh checkout still runs the rest.

`ctest --test-dir build -R '^(app_state|app_latest)$'` checks direct state/latest launches.
The latest-save checks cover normal file dates, backup copies, unchanged SRAM flushes, deleted
and imported saves, all four ROM folders, state-slot ordering and non-destructive failures.
SRAM is written only when its contents change and is flushed before saving a state. The local
`sram.sav.dates` records each valid slot's SHA1 and modification time in nanoseconds; a matching
hash permits retaining an unchanged slot's date across writes to another slot. Missing or stale
metadata falls back to SRAM's file time, and ambiguous normal-save ties open file selection.
The sidecar is not synced; saves received from another device follow the same fallback.

`ctest --test-dir build -R '^slot_hud$'` checks issue #45 using the native HUD routines and local
USA/EU ROMs. It simulates seed/bomb consumption while either extra slot borrows A or B, comparing
HUD tiles, icon graphics and sprite attributes before, during and after the press. It covers Ages'
underwater A slot and the fallback without separate X/Y boxes; gameplay keeps the borrowed item.
It also checks X/Y ammo counts (bombs, Bombchus and all five seed selections), BCD decoding,
and rendered digits in widescreen, side boxes and compact tabs, including zero and live decrements.

Two full-game movies are the main gate: the console-verified Ages TAS and the console-verified
Seasons TAS (`tas/README.md`), plus a recorded Seasons playthrough.

The headless runner replays a movie and checks it:

```bash
./build/oracles-run --rom ROM --boot roms/cgb_boot.bin --init-ram tas/gbhawk-wram0.txt \
  --tas tas/seasons-play.inputs --frames 265064 --verify-shadow --ref-check tas/seasons-play.ref
```

`--verify-shadow` runs every hooked C routine, replays the original code from the same state and
compares registers, memory and cycles. `--ref-check` compares the machine state every 60 frames with
the hashes the pure interpreter (`--no-hooks`) recorded. `oracles-native-run` replays movies on the
native build.

Both runners end with a hook census on stderr: how many routines are hooked, how many entries they
saw, and which saw none. That counter normally observes only the dispatcher, and a routine its ported
callers enter directly (`CALL_C`, `TAIL`) never reaches the dispatcher -- so the list says "never
dispatched", which is not evidence the routine never ran. `HOOKCENSUS=1` counts entries from ported C
too, at a table lookup per call, and the list then names what really never ran; `--verify-shadow`
counts them anyway. On a 4,000-frame Ages run the census goes from 162,317 entries to 728,900, and
580 routines leave the never-ran list.

`WRAMDUMP_AT=<first>-<last> WRAMDUMP_FILE=<path>` appends WRAM, HRAM, VRAM, OAM, IO and the palettes
as hex for those movie frames. If what it writes looks dead, check the harness is where you think it
is: `wRoomLayout` at `$cf00` cannot be zero in a loaded room.

`test_wide` checks the widescreen renderer against the game through both TAS movies: the middle 160
columns drawn its way equal the PPU's picture exactly, and what a side strip showed of the next room
matches that room's own picture once the movie reaches it (Seasons 96.8%, Ages 98.9% of the pixels;
the rest are things the player changed). `test_room` checks the ROM room decoder against every room
the movies load. `test_archive` checks the zip/gz reader against streams from a known-good
compressor.

## European ROMs

The European releases (`Legend of Zelda, The - Oracle of Ages (Europe) (En,Fr,De,Es,It).gbc`,
SHA1 `9f2dff3c46406839f839a8d535353dfc1e3e8670`, and `... Oracle of Seasons (Europe)
(En,Fr,De,Es,It).gbc`, `360b9408e569ba826212eac1ebea1b09573cb48c`) are 2 MB ROMs with five
languages: English, French, German, Italian and Spanish (`wActiveLanguage`, $c62a, 0-4). Most of
their code is the USA code, often moved; the text engine, the file menu (a ninth mode, the language
screen), name entry and a few dozen gameplay routines differ. RAM is laid out the same, so the save
format, the mods and the RAM symbols are shared. The region is the header's game code
(`rom[0x142] == 'P'`: AZ8P, AZ7P); `hooks.c` then selects the EU hook table, `syms_select` the EU
symbol column (`game_eu`), and `assets.c` the EU code map.

How the EU build is made, all from the USA symbols and the two ROMs:

- `tools/eu_sym.py` writes `ref/eu/{ages,seasons}_eu.sym` (and `src/hooks/extra*_eu.sym`,
  `alias_seasons_eu.sym`): every USA label carried to its EU address by aligning each code bank
  with its EU counterpart, then by the operands of already-placed code. About 96% are placed by
  the alignment, 2% between two placed neighbours, and 1.5% stay unplaced (data only the USA build
  uses).
- `tools/eu_hooks.py` keeps in the EU table the USA hooks whose routine is instruction-identical in
  the EU ROM (pointers relocated) and whose callees are kept too.
- `tools/eu_gen.py` transliterates the rest from the EU ROM (`src/game/eu/gen_*.c`, cycle-exact like
  `tools/transliterate.py`), following calls, jump tables and thread resume points to a fixed point,
  so the native build always finds C where the game goes.
- The shared C builds some pointers as `SYM(label) + n` under a nearby label, which can move by a
  different amount in the EU ROM. `tools/eu_operands.py` evaluates each one with the EU symbols
  against the operand the EU ROM has, and `tools/eu_fix_pointers.py` rewrites the ones that differ
  as `RV(usa, eu)` (`game_eu` picks the arm).
- `src/wide/room.c` and `item.c` carry the EU table addresses; the EU gfx header table has entries
  with one source per language, read with the RAM's language.

After C changes, `tools/eu_regen.sh AGES_EU.gbc SEASONS_EU.gbc` runs the steps after `eu_sym.py`
and ends with the pointer check. `test_eu` (with the EU ROMs in `roms/`) starts each EU ROM from a
USA movie's file data put in its battery RAM, enters every room of every group natively, and
compares the ROM room decoder with the rooms the game loaded. There is no EU movie; coverage beyond
that comes from comparing the native build with the interpreter frame by frame from saves:

```bash
./build/oracles-run --rom EU.gbc --tas IN.inputs --frames N --no-hooks --frame-hash-out fh.bin [--sram file.sav]
./build/oracles-native-run --rom EU.gbc --tas IN.inputs --frames N --frame-hash-check fh.bin [--sram file.sav]
```

`--sram` starts with that battery RAM; `WRAMDUMP_AT` takes a comma list of frames, so a USA movie
can yield the file data of many points in one run.

## Recording a playthrough

The recordings in `tas/` are the test suite. To extend the Seasons one:

```bash
./build/oracles "roms/Legend of Zelda, The - Oracle of Seasons (USA, Australia).gbc" roms/cgb_boot.bin --record tas/seasons-play.inputs
```

It resumes where the file ends (from a snapshot, without replaying) and writes the file every minute
and on quit. Loading a save state while recording rewinds the recording to that point. See
`tas/README.md` for re-recording the reference hashes afterwards.

## Save sync server

The server is not in this repository: it lives in **save-sync-server** (Fastify, Drizzle,
PostgreSQL), which serves this app through its `oracles` profile and is meant to serve others too. The address
the apps use is the CMake setting `ORACLES_SYNC_URL`; a device can point elsewhere with `url=` in
`sync.ini` in its app folder.

Accounts are a 16-digit code, no passwords. Synced files are each game's save, the save-state slots
with their pictures and item buttons, and the shared settings — never ROM-derived files. The app
syncs when the launcher opens, before a game starts, and when leaving a game or the app. A failed
sync is retried after 5 s, then twice as long each time up to every 5 minutes, and at once when the
app returns to the foreground; a running game's files wait for the game to end. When a save changed
on two devices since they last synced, the app shows a KEEP WHICH? screen; the side the player
turns down is kept as `<name>.bak` beside it, since the server's history holds only versions that
reached it.

Save states move between every platform (all 64-bit builds share one layout); only a build with a
different state format refuses one.

HTTP uses the system's own TLS: libcurl (macOS, Linux; sync is off without it), WinHTTP, and
Android's HttpURLConnection.

```bash
ORACLES_SYNC_URL=http://host ./build/test_sync_http   # check a running server
```

The `sync_flow` test plays two devices against the real server: a conflict kept each way, and a
save made offline that the retry uploads. It runs the server from the pinned container image named
at the top of `tests/test_sync_flow.py` — the save-sync-server image that serves an in-memory
database and starts empty — so it needs Docker and the Seasons ROM, and skips without either. Bump
pin (by digest) when the server's API changes.

```bash
ORACLES_SYNC_IMAGE=save-sync-server:test ctest --test-dir build -R sync_flow   # built locally
```

## Android

Only in the original project; the folder `android/` is not part of this repository.

`oracles-native` also builds as an Android app (arm64, Android 8+). Needs the Android SDK with
platform 35, build-tools 35, NDK 27.2.12479018 and CMake 3.31.6 (`sdkmanager` installs them), and a
JDK; `android/local.properties` names the SDK (`sdk.dir=...`).

```bash
cd android
./gradlew assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

A debug APK is `org.oracles.test`, named "Oracles test": it installs beside a released copy, with
its own saves. The build runs this repo's CMake with SDL 3.4.16 from source (its Java glue is vendored in
`android/app/src/main/java/org/libsdl/app`, same release) and optimises the engine in debug APKs too.
Push a ROM somewhere the picker can reach it, e.g. `adb push ROM /sdcard/Download/`.
`adb logcat -s oracles` shows the engine's messages.

## Releases

This edition is released by hand: raise `VERSION`, write a section `### vX.Y.Z` into both halves of `CHANGELOG.md` (it becomes the release notes), build
Linux and the `release` target for Windows, and upload one ZIP for each. What follows is how the original project does it.

A change to `VERSION` pushed to `main` builds macOS (universal DMG), Windows (x64 zip),
Linux (x86_64 AppImage) and Android (arm64 APK), then publishes `v<VERSION>` as the latest release.
All four platform builds must succeed before publication. The workflow is
`.github/workflows/release.yml`. The APK is signed with the release key from the repository secrets
`ANDROID_KEYSTORE_B64`, `ANDROID_KEYSTORE_PASSWORD` and `ANDROID_KEY_ALIAS` (debug-signed, with a
warning, when they are missing).

## Layout

- `src/core/`, `src/hw/`: SM83 CPU, memory bus, PPU, APU, timers.
- `src/game/`: the game in C, one file per disassembly file; `src/game/seasons/` holds the
  Seasons-only code.
- `src/hooks/`: the address-to-function tables and the lists the generators read.
- `src/rt/`: the native runtime (no interpreter).
- `src/platform/`: the SDL apps and the headless runner; `archive.c` reads the ROM, unpacking a zip
  or gz with its own inflate so the apps need no compression library.
- `src/ui/`: the menus' state machines (`home.c` is the main menu, `menu.c` pause and slots,
  `settings.c`, `controls.c`, `syncui.c`), the touch controls' layout and hit areas (`touch.c`, in
  game pixels), and the screen filters. Keys, pads and taps all go through the same `*_press` functions.
- `src/gui/`: the menus drawn at the screen's resolution, over the game: Clay lays them out, SDL
  draws them (`gui.c`): Alegreya Sans, headings in Almendra, VT323 on the touch controls. `look.c` dresses the elements: frames, wood, parchment, plaques, bars and
  the pointer, all in whole ornament pixels, chosen by `.userData = gui_look(...)`. `widgets.c` holds the shared pieces (rows, headers, tabs, pages,
  lists); each screen has its own file (`pause.c` also has the message and the sync wait,
  `home.c`, `slots.c`, `settings.c`, `controls.c`, `sync.c`), `pad.c` draws the touch controls,
  and `screens.h` is what the app calls. A tap moves the selection and becomes the same button a key would give. Tests tap rows
  with `^Element.index` in `ORACLES_TEST_KEYS`.
- `src/wide/`: the widescreen renderer, the ROM room decoder, and `item.c`, which decodes an
  item's status-bar icon from the ROM so the X and Y slots can be shown beside the bar.
- `src/sync/`: the save-sync client.
- `src/mods/`: the mod host — Lua, the `oracles` API, and the overlay mods draw into. `MODDING.md`
  (repo root) is its player-facing reference, and `test_mods` fails the build if that file and the
  API a loaded mod actually sees ever disagree, in either direction — the same kind of gate
  `native_binary` is for leaked ROM bytes. `test_mods` itself never links `src/platform/app.c`, so
  the `mods_room` ctest drives the real app (ROM-labelled, `tests/test_mods_room.py`) through the
  start of the Seasons movie with a mod watching `on_room_change`, to pin `app.c`'s own copy of the
  current-room address against the engine's (`test_room.c`'s `record_cb`) rather than by convention.
- `third_party/lua/`: Lua 5.4.9 (MIT), the mod runtime.
- `third_party/xbrz/`, `third_party/hqx/`: the two pixel-art scalers (GPLv3 and LGPL 2.1) behind
  the XBRZ and HQX screen filters, wrapped by `src/ui/upscale.cpp`.
- `third_party/clay/`, `third_party/stb/`, `third_party/fonts/`: the layout library (zlib), the
  font rasteriser (public domain) and the fonts VT323, Alegreya Sans and Almendra (OFL) behind `src/gui/`; they are embedded at build
  time by `cmake/embed.cmake`. Each folder's `README.md`
  lists what was changed locally.
- `tools/`: generators and the audits run on every change.
- `tas/`: input movies and reference hashes (only in the original project).
- `ref/oracles-disasm/`: the community disassembly (not included, see [Getting started](#getting-started)), used for symbols and routines.

## Randomizer prototype

`tools/randomizer/generate.py` generates deterministic treasure placements from an authored world
logic file, verifies progression independently, and exports an API 2 Lua mod with a spoiler.
The `--preset seasons-d1-optional` preview shuffles the map, compass and Gasha chests in D1,
with progression left vanilla. Full-game location logic, progressive items and save/seed binding
are still required. See
[the format and implementation checklist](tools/randomizer/README.md).

`python3 tests/test_randomizer.py` (also the `randomizer` CTest) tests synthetic progression graphs,
self-lock rejection, deterministic seeds, pool preservation and export. No ROM is required.

`randomizer_replay` checks a generated D1 seed through real native-engine treasure pickups and
inventory changes using the local Seasons USA ROM and recording. It is a pickup integration test,
not a proof of full-dungeon completion; see the preset's validation limits in its README.
