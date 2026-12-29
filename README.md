# Oracle of Ages + Seasons: Co-op & Multiworld

**Two classic Zelda adventures, connected into one game, for one to three players.**
Native PC port · online co-op · a randomizer across both worlds · Windows & Linux

[**Download v1.4.2**](https://github.com/flo190919-byte/oracles-coop-edition/releases/latest) · [English](#english) · [Deutsch](#deutsch) · [FAQ](#faq-and-first-aid) · [Changelog](CHANGELOG.md) · License: [GPL-3.0](LICENSE)

![Three players fight a boss together and share its health bar](docs/coop.png)

> [!IMPORTANT]
> **No ROMs included / Keine ROMs enthalten.** You need your own, legally obtained copies of both games (European or USA version). / Du brauchst deine eigenen, legal erworbenen Kopien beider Spiele (Europa- oder USA-Version).

Built on **[kirby-letsgo/oracles-decomp](https://github.com/kirby-letsgo/oracles-decomp)**, which recreates the games in C. This is a modified version of it and not part of the original project.

---

## English

### At a glance

| | |
|---|---|
| **Co-op for three** | Play together online or on your home network. Windows and Linux can join each other. |
| **No port forwarding, mostly** | A lobby code is enough: UDP hole punching and UPnP connect the players directly. |
| **Both worlds in one game** | Travel between Labrynna (*Ages*) and Holodrum (*Seasons*) at any time, with items that cross over. |
| **Randomizer** | Solo, co-op, multiworld or against each other, across up to 359 places in the two games. |
| **Daily seed & boss rush** | The same seed for everybody each day, or a roguelike run through 19 bosses with rewards to choose. |
| **Race mode** | A clock, one seed code for all, no shortcuts, and a ranking at the end. |
| **Characters** | Play as Link, Nayru, Din, Farore, Zelda or Impa, unlock four more, and earn tunic colours with achievements. |
| **Reverse finale** | Play as an unlocked character, and somebody else is waiting in the last fight. |
| **Tracker** | Items, dungeons, keys and hints at a glance in the pause menu. |

### Screenshots

**Start hub with character preview, and the setup with its three tabs**

![Start hub and randomizer setup](docs/hub.png)

**The widescreen item menu: cross-world items from the other world on the right**

![Item menu with cross-world items](docs/inventory.png)

**Tile tracker and dungeon checklist**

![Tracker](docs/tracker.png)

### Getting started

You need your own ROMs of *Oracle of Ages* and *Oracle of Seasons*: the unmodified **European** versions (the USA versions work, too). The randomizer and travelling between the worlds need both.

**Windows**
1. Download `Oracles-Coop-v1.4.2-Windows.zip` from the [releases](https://github.com/flo190919-byte/oracles-coop-edition/releases/latest) and unpack it.
2. Start `Oracles.exe`. If Windows warns about an unknown program (the file is not signed), choose "More info", then "Run anyway".

**Linux and Steam Deck**
1. Download `Oracles-Coop-v1.4.2-Linux.zip` and unpack it (64-bit, glibc 2.35 or newer).
2. Start `./Oracles`. If it is not executable: `chmod +x Oracles`. The Steam Deck has not been tested yet.

**Then, on both**
1. Choose "Add a ROM" in the hub, once for each game.
2. Alone: set up "New game & randomizer" and start.
3. Together: the host chooses "Open lobby" and passes the code on. The others choose "Join a lobby" and enter it. Everyone needs the same version.

### Features

**Playing together**
- Up to three players with a lobby code, on your home network or over the internet, mostly without port forwarding (UDP hole punching, UPnP). Windows and Linux play together.
- See the others in the same room, with names and tunic colours, and on the world and dungeon maps.
- **Ping:** a short tap on Select/Back, or `P`, shows everyone where you are, in the room and on the map, with a sound.
- **Presents:** give rupees and appraised rings to other players.
- The Switch Hook works on other players, too, in both games.
- **Lift and throw each other:** with the Power Bracelet, as far as a bomb flies. Whoever is carried can jump off, and always comes down on firm ground.
- **Magnet Gloves on players:** pull another player to you, over gaps too, or push him away. Whoever is pulled can jump off with a button.
- **Friendly fire / PvP:** a switch for the host, in the setup and under pause → multiplayer, at any time during the game. Weapons then hurt or stun other players, and hard hits and knockouts make them drop some of their own rupees for anybody to pick up. Closed in the boss rush.
- **Shared boss fights:** one health bar in the same boss room, 1.75 times for two, 2.5 times for three. Can be switched off.
- **Boss health bar:** shows how much health a boss has left, alone, too. On or off in the setup.

**Five ways to play**
- **Normal game:** both games as they were, alone or together in one world.
- **Co-op randomizer:** the same shuffled worlds for everyone. What one player finds, all get.
- **Multiworld:** everyone has worlds of their own, and what you find may belong to anyone.
- **Versus race:** everyone plays the same seed alone, at the same time. The first to beat Ganon wins.
- **Boss rush (roguelike):** 19 fights in four acts, from Aquamentus to Ganon, against the clock. You begin with 5 hearts and simple gear. After each win 2 hearts come back, and three podiums hold a reward each: survival, attack, or gadgets and rings. In co-op every player has three of his own. Everybody chooses one, then the next arena follows by itself. What a boss cannot be beaten without is lent for that fight. Whoever falls has lost the run and begins again at fight 1. In co-op the fallen come back when the others win the fight; the run is lost when all have fallen. Alone or for up to three, with shared boss health.
- **Daily seed (today):** one button in the hub. Seed and rules come from the date, so everybody has the same run that day.

**A randomizer across both worlds**
- Shuffles chests, keys, shops and prices, gifts, minigames, essences, gasha nuts, dungeon entrances and final bosses, each with its own switch.
- **Trades & heart pieces:** both trading sequences (24 stations and the two Noble Swords) and 16 free pieces of heart join the pool. Traders still ask for their thing, but give a mixed find, and you keep what you trade.
- **Essence goal:** 8 essences per world as in the original, 1 to 8 per world, 1 to 16 of both worlds together, or a number between 4 and 14 the seed draws. The Maku Tree and the tracker tell how many are needed.
- **Race mode:** a clock in the picture from the first step until Ganon falls, a seed code to compare, a ranking for all. No `spoiler.txt`, save states, F5 jump, emergency warp, fast-forward, cheats, or mods that change the game.
- Every seed can be finished. A `spoiler.txt` shows a way through (not in race mode). It is written when a run starts, into a folder of its own for each run:
  - Windows: `%APPDATA%\oracles-decomp\oracles\randomizer\<run>\spoiler.txt`
  - Linux: `~/.local/share/oracles-decomp/oracles/randomizer/<run>/spoiler.txt`
- **Cross-world items:** Switch Hook, Cane of Somaria and Seed Shooter in Holodrum, Magnetic Gloves, Slingshot, Roc's Cape and Magic Boomerang in Labrynna, to the right of the item menu. The satchel, bombs, feather, bracelet and whatever else both games have stay in their own world, unless you switch on the shared inventory.
- **Travel:** Nayru (Vasu's shop and Lynna City in the past) and Din take Link to the other world, and so do the Harp of Ages in Holodrum and the Rod of Seasons in Labrynna.
- **Characters:** Link, Nayru, Din, Farore, Zelda and Impa at once; four secret characters to be unlocked. Only the looks change, and everybody sees them.
- **Reverse finale:** whoever plays as an unlocked character meets somebody else in the last fight.
- **Mods:** Lua mods from the `mods/` folder, switched on and off in the hub, with an example to start from ([MODDING.md](MODDING.md)).
- **Companion flutes:** optionally three separate flutes for Ricky, Dimitri and Moosh in the pool; `Select` on the flute changes between the ones found.
- **Owl hints:** owl statues name something important you can get right now, and exactly where it lies. All players share the log.
- **Entrances:** with the dungeon entrances mixed, `Items & checklist > Entrances` lists all 16. Each reads `???` until somebody goes in; from then on it tells the dungeon behind it, with its keys and essence, to all players of a co-op run.
- **Seed trees always bear:** in a run every seed tree of both worlds is grown from the beginning and full whenever you come to it, in all seasons.
- **Bought hints:** in the pause menu, `Items & checklist > Hints`, 50 rupees buy a progress hint: something important you can get right now, and exactly where it is. Not in race mode and not with a daily seed.
- **Extra rules**, each with its own switch: hero mode (no hearts from grass and enemies, double damage), shared hearts (one bar of life for all), chaos chests (every tenth to fifteenth chest has a surprise) and music shuffle across both games.
- **Setup code:** copies seed, mode and all switches as a short text (`ORC12-...`) and takes one over from the clipboard.
- Presets, starting sword, intro skip, enemy damage 1x to 4x, faster enemies.

**Comfort**
- Start hub with a live lobby, for mouse, keyboard and controller
- A tile tracker for items and dungeons with a progress bar in the pause menu
- Travel between the worlds in Vasu's shop (or `F5`), the true finale in both directions
- **Rings** in the pause menu: appraise found rings, fill the ring box and put one on without the way to Vasu
- **22 achievements**; six of them open new tunic colours for Link
- **Run summary** after the last boss: time, places found, deaths, finds of the others and the setup code, also as `summary.txt`
- Emergency warp, save states, widescreen, screen filters
- **As many randomizer runs as you like:** `Continue randomizer` lists them all with mode, seed, progress, time played and date. Go on with any of them, or delete it.

The menus are in German or English: change it with the `DE | EN` switch at the top right of the hub or in the settings. A few rare messages are English only.

### Controls

| | Keyboard | Controller |
|---|---|---|
| Walk | Arrow keys | D-pad, stick |
| A / B | `X` / `Z` | A / X |
| Start / Select (map) | `Enter` / `Backspace` | Start / Back |
| Ping (with others connected) | `P` | tap Back (map: tap twice) |
| Pause menu | `Esc` | hold Back |
| Multiplayer | `F6` | pause menu |
| Other world | `F5` | Vasu's shop |
| World inventory (in the item menu) | `Q` / `E` | L / R |

Buttons can be changed in the settings.

### Network and privacy

The games talk to each other directly (UDP). To find each other over the internet, the program asks public STUN servers for its own address and leaves it, encrypted, with the service ntfy.sh. The internet code contains the host's address, so give it to friends only. Errors and network messages go to `log.txt` in the data folder, without lobby codes and addresses.

### Building

You need CMake 3.25 or newer, Ninja, a C and C++ compiler and Python 3. CMake downloads SDL3 and rcheevos itself. On Debian and Ubuntu `tools/linux_deps.sh` installs what is needed.

```bash
# Linux
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DORACLES_SDL_VENDORED=ON
cmake --build build --target oracles-native

# Windows, with MinGW-w64 on Linux; the result is in Release/
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake -DORACLES_SDL_VENDORED=ON
cmake --build build-win --target release
```

**Building on this:** 1.4.2 is the last big release planned here, and everybody is welcome to go on from it, under the same license. [DEVELOPMENT.md](DEVELOPMENT.md#getting-started) explains the code and how to begin, [MODDING.md](MODDING.md) the Lua mods, which need no compiler. The original project's Android app, test ROMs, memory dumps and input recordings are not included here. Tests that need them are skipped.

### License

**[GNU General Public License, version 3](LICENSE)**, like the original project. Whoever passes the program on, changed or not, has to offer the source code under the same license. Licenses of the libraries used: [LICENSE-THIRD-PARTY.txt](LICENSE-THIRD-PARTY.txt). The randomizer's places and logic are based on [oracles-randomizer-ng](https://github.com/Stewmath/oracles-randomizer-ng).

This is an unofficial fan project with no connection to Nintendo or Capcom. *The Legend of Zelda* and the game titles belong to their owners. The repository and the downloads contain **no ROMs, graphics files or music** from the games; only the screenshots in `docs/` show the running program. What the program shows of them it reads at run time from your own ROMs. The program code recreates how the originals behave.

The original project and this extension were written largely with the help of AI.

### FAQ and first aid

**Where are my saves and `spoiler.txt`?** In the data folder, not beside the program:

| | Data folder |
|---|---|
| Windows | `%APPDATA%\oracles-decomp\oracles` (press Windows key + R and paste it) |
| Linux, Steam Deck | `~/.local/share/oracles-decomp/oracles` |

- Every randomizer run has a folder of its own in `randomizer/<run>/`, with its saves, `spoiler.txt` and, once it is finished, `summary.txt`. Races, daily seeds and the boss rush have no `spoiler.txt`.
- The normal games are saved in the folders `ages-eu` and `seasons-eu` (USA versions: `ages` and `seasons`). A normal game that a new one replaces is copied to `backup_previous/`.
- Updating is safe: unpack the new version wherever you like and start it, the data folder stays.

**The lobby does not connect.**
1. Does everybody have the same version? The hub shows it at the top.
2. Over the internet the host passes on the code under "Internet", at home the one under "Home network", and leaves the lobby open.
3. Let the program through the firewall (UDP, port 7777). Windows asks when you host for the first time.
4. "Symmetric NAT" (often mobile networks): let somebody else host, use another network, or a VPN such as Tailscale with the home network code.
5. The reason is in the menu and in `log.txt` in the data folder.

**I am stuck.** Pause (`Esc`) > "Emergency warp" takes you to the starting town, and you keep everything. In a race it is locked until you give the race up in the pause menu. Travelling to the other world and back also ends in Vasu's shop.

**Do Windows and Linux play together?** Yes, in every mode, as long as everybody has the same version.

**A setup code is refused.** Copy all of it, from `ORC12-` to the last character. One wrong character is enough for it to be refused.

**Why don't I hear the shuffled music?** It needs both games in the hub.

---

## Deutsch

### Auf einen Blick

| | |
|---|---|
| **Koop zu dritt** | Gemeinsam online oder im Heimnetz spielen. Windows und Linux spielen zusammen. |
| **Meist ohne Portfreigabe** | Ein Lobby-Code genügt: UDP Hole Punching und UPnP verbinden die Spieler direkt. |
| **Beide Welten in einem Spiel** | Jederzeit zwischen Labrynna (*Ages*) und Holodrum (*Seasons*) reisen, mit Items, die in beiden Welten gehen. |
| **Randomizer** | Solo, Koop, Multiworld oder gegeneinander, über bis zu 359 Fundorte in beiden Spielen. |
| **Daily Seed & Boss-Rush** | Jeden Tag derselbe Seed für alle, oder ein Roguelike-Lauf durch 19 Bosse mit Belohnungen zur Wahl. |
| **Race-Modus** | Stoppuhr, ein Seed-Code für alle, keine Abkürzungen und am Ende eine Rangliste. |
| **Charaktere** | Spiele als Link, Nayru, Din, Farore, Zelda oder Impa schalte vier weitere frei und verdiene dir Tunika-Farben mit Erfolgen. |
| **Finale andersherum** | Mit einer freigeschalteten Figur wartet im letzten Kampf jemand anderes auf dich. |
| **Tracker** | Items, Dungeons, Schlüssel und Hinweise auf einen Blick im Pausemenü. |

Die Screenshots stehen [oben im englischen Teil](#screenshots). Das Spiel selbst gibt es auf Deutsch und Englisch.

### Loslegen

Du brauchst deine eigenen ROMs von *Oracle of Ages* und *Oracle of Seasons*: die unveränderten **Europa-Fassungen** (die USA-Fassungen gehen auch). Für Randomizer und Weltenreise sind beide nötig.

**Windows**
1. `Oracles-Coop-v1.4.2-Windows.zip` bei den [Releases](https://github.com/flo190919-byte/oracles-coop-edition/releases/latest) herunterladen und entpacken.
2. `Oracles.exe` starten. Warnt Windows vor einem unbekannten Programm (die Datei ist nicht signiert): „Weitere Informationen“, dann „Trotzdem ausführen“.

**Linux und Steam Deck**
1. `Oracles-Coop-v1.4.2-Linux.zip` herunterladen und entpacken (64 Bit, glibc ab 2.35).
2. `./Oracles` starten. Ist die Datei nicht ausführbar: `chmod +x Oracles`. Auf dem Steam Deck ist es noch nicht getestet.

**Danach auf beiden**
1. Im Hub „ROM hinzufügen“ wählen, einmal für jedes Spiel.
2. Allein: „Neues Spiel & Randomizer“ einrichten und starten.
3. Zusammen: Der Host wählt „Lobby öffnen“ und gibt den Code weiter. Die anderen wählen „Lobby beitreten“ und geben ihn ein. Alle brauchen dieselbe Version.

### Was drin ist

**Zusammen spielen**
- Bis zu drei Spieler per Lobby-Code, im Heimnetz oder übers Internet, meist ohne Portfreigabe (UDP Hole Punching, UPnP). Windows und Linux spielen zusammen.
- Mitspieler sind im selben Raum zu sehen, mit Namen, Tunika-Farbe und auf Welt- und Dungeonkarte.
- **Ping:** kurz Select/Back am Controller oder `P` zeigt allen, wo du bist, im Raum und auf der Karte, mit Ton.
- **Schenken:** Rubine und geschätzte Ringe an Mitspieler abgeben.
- Der Tauschhaken wirkt auch auf Mitspieler, in beiden Spielen.
- **Mitspieler hochheben und werfen:** mit dem Kraftarmband, so weit wie eine Bombe fliegt. Wer getragen wird, kann abspringen und landet immer auf festem Boden.
- **Magnethandschuhe wirken auf Mitspieler:** heranziehen, auch über Löcher, oder wegstoßen. Wer gezogen wird, kann mit einer Taste abspringen.
- **Friendly Fire / PvP:** ein Schalter für den Host, im Setup und unter Pause → Mehrspieler, jederzeit im laufenden Spiel. Waffen verletzen oder betäuben dann auch Mitspieler, und bei harten Treffern und K.o. fallen eigene Rubine auf den Boden, die jeder aufheben kann. Im Boss-Rush gesperrt.
- **Gemeinsame Bosskämpfe:** ein geteilter Lebensbalken im selben Bossraum, 1,75-fach zu zweit, 2,5-fach zu dritt. Abschaltbar.
- **Boss-Lebensleiste:** zeigt auch allein, wie viel Leben ein Boss noch hat. Im Setup an oder aus.

**Fünf Arten zu spielen**
- **Normales Spiel:** beide Spiele wie im Original, allein oder gemeinsam in einer Welt.
- **Koop-Randomizer:** dieselben gemischten Welten für alle. Was einer findet, bekommen alle.
- **Multiworld:** Jeder hat eigene Welten, und dein Fund kann jedem gehören.
- **Gegeneinander:** Jeder spielt denselben Seed für sich, alle zur selben Zeit. Wer Ganon zuerst besiegt, gewinnt.
- **Boss-Rush (Roguelike):** 19 Kämpfe in vier Akten, von Aquamentus bis Ganon, auf Zeit. Du beginnst mit 5 Herzen und einfacher Ausrüstung. Nach jedem Sieg kommen 2 Herzen zurück, und auf drei Podesten liegt je eine Belohnung: Überleben, Angriff oder Gadgets und Ringe. Im Koop hat jeder Spieler seine eigenen drei. Jeder wählt eine, dann geht es von selbst in die nächste Arena. Was ein Boss zwingend verlangt, gibt es für den Kampf geliehen. Wer besiegt wird, hat den Lauf verloren und beginnt wieder bei Kampf 1. Im Koop kommen Besiegte zurück, wenn die anderen den Kampf gewinnen; verloren ist erst, wenn alle besiegt sind. Allein oder bis zu dritt, mit gemeinsamem Bossleben.
- **Daily Seed (Heute):** ein Knopf im Hub. Seed und Regeln kommen aus dem Datum, an einem Tag spielen also alle dasselbe.

**Randomizer über beide Welten**
- Mischt Truhen, Schlüssel, Läden und Preise, Geschenke, Minispiele, Essenzen, Gasha-Nüsse, Dungeon-Eingänge und Endbosse, jeweils einzeln schaltbar.
- **Tauschquest & freie Herzteile:** Beide Tauschketten (24 Stationen und die beiden Edelschwerter) und 16 freie Herzteile kommen in den Pool. Wer tauscht, will sein Ding wie immer sehen, gibt aber einen gemischten Fund her, und du behältst, was du tauschst.
- **Essenz-Ziel:** 8 Essenzen je Welt wie im Original, 1 bis 8 je Welt, 1 bis 16 aus beiden Welten zusammen oder eine Zahl von 4 bis 14, die der Seed auslost. Der Maku-Baum und der Tracker sagen, wie viele es sein müssen.
- **Race-Modus:** Stoppuhr im Bild vom ersten Schritt bis zum Sieg über Ganon, ein Seed-Code zum Vergleichen, eine Rangliste für alle. Ohne `spoiler.txt`, Save-States, F5-Sprung, Notfall-Warp, Vorspulen, Cheats und Mods, die das Spiel ändern.
- Jeder Seed ist schaffbar. Eine `spoiler.txt` zeigt den Lösungsweg (nicht im Race-Modus). Sie entsteht beim Start eines Durchgangs, in einem eigenen Ordner je Durchgang:
  - Windows: `%APPDATA%\oracles-decomp\oracles\randomizer\<Durchgang>\spoiler.txt`
  - Linux: `~/.local/share/oracles-decomp/oracles/randomizer/<Durchgang>/spoiler.txt`
- **Cross-Items:** Tauschhaken, Somaria-Stab und Blasrohr in Holodrum, Magnethandschuhe, Schleuder, Greifenmantel und magischer Bumerang in Labrynna, rechts neben dem Item-Menü. Saatbeutel, Bomben, Feder, Armband und was sonst beide Spiele kennen, bleiben in ihrer Welt, außer du schaltest das Gemeinsame Inventar ein.
- **Reisen:** Nayru (Vasus Laden und Lynna-Stadt in der Vergangenheit) und Din bringen Link in die andere Welt, ebenso die Harfe der Zeiten in Holodrum und der Stab der Jahreszeiten in Labrynna.
- **Charaktere:** Link, Nayru, Din, Farore, Zelda und Impa sofort, vier geheime Charaktere zum Freischalten. Nur das Aussehen ändert sich, alle Mitspieler sehen es.
- **Finale andersherum:** Wer eine freigeschaltete Figur spielt, trifft im letzten Kampf auf jemand anderen.
- **Mods:** Lua-Mods aus dem `mods/`-Ordner, im Hub ein- und ausschaltbar, mit einem Beispiel zum Anfangen ([MODDING.md](MODDING.md), auch auf Deutsch).
- **Begleiter-Flöten:** auf Wunsch drei einzelne Flöten für Ricky, Dimitri und Moosh im Pool; `Select` auf der Flöte wechselt zwischen den gefundenen.
- **Eulen-Hinweise:** Eulenstatuen nennen etwas Wichtiges, das du jetzt schon holen kannst, mit genauem Fundort. Das Logbuch teilen alle Mitspieler.
- **Eingänge:** Sind die Dungeon-Eingänge gemischt, stehen unter `Items & Checkliste > Eingänge` alle 16. Bei jedem steht `???`, bis jemand hineingeht. Ab dann steht dort der Dungeon dahinter mit Schlüsseln und Essenz, im Koop für alle.
- **Kern-Bäume tragen immer:** Im Randomizer sind alle Kern-Bäume beider Welten von Anfang an ausgewachsen und bei jedem Besuch voll, zu jeder Jahreszeit.
- **Gekaufte Hinweise:** Im Pausemenü unter `Items & Checkliste > Hinweise` gibt es für 50 Rubine einen Fortschritts-Hinweis: ein wichtiges Item, das du jetzt schon holen kannst, mit genauem Fundort. Nicht im Race-Modus und nicht im Daily Seed.
- **Zusatzregeln**, einzeln schaltbar: Hero-Mode (keine Herzen aus Gras und von Gegnern, doppelter Schaden), Koop-Seelenband (eine Lebensleiste für alle), Chaos-Truhen (jede zehnte bis fünfzehnte Truhe hält eine Überraschung bereit) und Musik-Shuffle über beide Spiele.
- **Setup-Code:** kopiert Seed, Modus und alle Schalter als kurzen Text (`ORC12-...`) und übernimmt einen aus der Zwischenablage.
- Presets, Start-Schwert, Intro überspringen, Gegner-Schaden 1x bis 4x, schnellere Gegner.

**Komfort**
- Start-Hub mit Lobby-Vorschau, Bedienung mit Maus, Tastatur und Controller
- Kachel-Tracker für Items und Dungeons mit Fortschrittsbalken im Pausemenü
- Menüs auf Deutsch und Englisch, umschaltbar mit `DE | EN` oben rechts im Hub und in den Einstellungen
- Reise zwischen den Welten in Vasus Laden (oder `F5`), wahres Finale in beiden Richtungen
- **Ringe** im Pausemenü: gefundene Ringe schätzen lassen, die Ring-Box füllen und einen anlegen, ohne den Weg zu Vasu
- **22 Erfolge**, sechs davon öffnen neue Tunika-Farben für Link
- **Abschluss-Statistik** nach dem letzten Boss: Zeit, Fundorte, Tode, Funde der Mitspieler und Setup-Code, auch als `summary.txt`
- Notfall-Warp, Speicherstände, Breitbild, Bildfilter
- **Beliebig viele Randomizer-Durchgänge nebeneinander:** `Randomizer fortsetzen` zeigt alle mit Modus, Seed, Fortschritt, Spielzeit und Datum. Jeden kannst du weiterspielen oder löschen.

### Steuerung

| | Tastatur | Controller |
|---|---|---|
| Laufen | Pfeiltasten | Steuerkreuz, Stick |
| A / B | `X` / `Z` | A / X |
| Start / Select (Karte) | `Enter` / `Backspace` | Start / Back |
| Ping (mit Mitspielern) | `P` | Back kurz tippen (Karte: zweimal) |
| Pausemenü | `Esc` | Back halten |
| Mehrspieler | `F6` | Pausemenü |
| Andere Welt | `F5` | Vasus Laden |
| Welt-Inventar (im Item-Menü) | `Q` / `E` | L / R |

Die Tasten lassen sich in den Einstellungen ändern.

### Netzwerk und Datenschutz

Die Spiele sprechen direkt miteinander (UDP). Damit sich Host und Mitspieler übers Internet finden, fragt das Programm öffentliche STUN-Server nach der eigenen Adresse und hinterlegt sie verschlüsselt beim Dienst ntfy.sh. Der Internet-Code enthält die Adresse des Hosts: Gib ihn nur an Freunde weiter. Fehler und Netzwerkmeldungen stehen in `log.txt` im Datenordner, ohne Lobby-Codes und Adressen.

### Selbst bauen

Nötig sind CMake ab 3.25, Ninja, ein C- und C++-Compiler und Python 3. SDL3 und rcheevos lädt CMake selbst herunter. Unter Debian und Ubuntu richtet `tools/linux_deps.sh` alles ein.

```bash
# Linux
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DORACLES_SDL_VENDORED=ON
cmake --build build --target oracles-native

# Windows, mit MinGW-w64 unter Linux; das Ergebnis liegt in Release/
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64-x86_64.cmake -DORACLES_SDL_VENDORED=ON
cmake --build build-win --target release
```

**Weiterbauen:** 1.4.2 ist die letzte große Version, die hier geplant ist. Jeder darf unter derselben Lizenz darauf aufbauen. Wie der Code aufgebaut ist und wie man anfängt, steht in [DEVELOPMENT.md](DEVELOPMENT.md#getting-started) (englisch), Lua-Mods, für die man keinen Compiler braucht, in [MODDING.md](MODDING.md). Android-App, Test-ROMs, Speicherauszüge und Eingabeaufzeichnungen des Originalprojekts sind hier nicht enthalten. Tests, die sie brauchen, werden übersprungen.

### Lizenz

**[GNU General Public License, Version 3](LICENSE)**, wie das Originalprojekt. Wer das Programm weitergibt, auch verändert, muss den Quellcode unter derselben Lizenz anbieten. Lizenzen der verwendeten Bibliotheken: [LICENSE-THIRD-PARTY.txt](LICENSE-THIRD-PARTY.txt). Orte und Logik des Randomizers beruhen auf [oracles-randomizer-ng](https://github.com/Stewmath/oracles-randomizer-ng).

Dies ist ein inoffizielles Fanprojekt ohne Verbindung zu Nintendo oder Capcom. *The Legend of Zelda* und die Spieltitel gehören ihren Inhabern. Das Repository und die Downloads enthalten **keine ROMs, Grafikdateien oder Musik** aus den Spielen; nur die Screenshots in `docs/` zeigen das laufende Programm. Was das Programm davon zeigt, liest es zur Laufzeit aus deinen eigenen ROMs. Der Programmcode bildet das Verhalten der Originale nach.

Das Originalprojekt und diese Erweiterung wurden zu großen Teilen mit KI-Unterstützung geschrieben.

### FAQ und Erste Hilfe

**Wo liegen meine Spielstände und die `spoiler.txt`?** Im Datenordner, nicht neben dem Programm:

| | Datenordner |
|---|---|
| Windows | `%APPDATA%\oracles-decomp\oracles` (Windows-Taste + R, dann einfügen) |
| Linux, Steam Deck | `~/.local/share/oracles-decomp/oracles` |

- Jeder Randomizer-Durchgang hat seinen Ordner unter `randomizer/<Durchgang>/`, mit Spielständen, `spoiler.txt` und nach dem Ende `summary.txt`. Rennen, Daily Seeds und der Boss-Rush haben keine `spoiler.txt`.
- Die normalen Spiele liegen in `ages-eu` und `seasons-eu` (USA-Fassungen: `ages` und `seasons`). Ein normales Spiel, das ein neues ersetzt, wird vorher nach `backup_previous/` kopiert.
- Aktualisieren ist gefahrlos: neue Version irgendwo entpacken und starten, der Datenordner bleibt.

**Die Lobby verbindet nicht.**
1. Haben alle dieselbe Version? Sie steht oben im Hub.
2. Übers Internet gibt der Host den Code unter „Internet“ weiter, daheim den unter „Heimnetz“, und lässt die Lobby offen.
3. Das Programm durch die Firewall lassen (UDP, Port 7777). Windows fragt beim ersten Hosten.
4. „Symmetrisches NAT“ (oft Mobilfunk): jemand anderes hostet, ein anderes Netz oder ein VPN wie Tailscale mit dem Heimnetz-Code.
5. Der Grund steht im Menü und in `log.txt` im Datenordner.

**Ich stecke fest.** Pause (`Esc`) > „Notfall-Warp“ bringt dich in die Startstadt, und du behältst alles. Im Rennen ist er gesperrt, bis du es im Pausemenü aufgibst. Auch eine Reise in die andere Welt und zurück endet in Vasus Laden.

**Spielen Windows und Linux zusammen?** Ja, in jedem Modus, solange alle dieselbe Version haben.

**Ein Setup-Code wird abgelehnt.** Kopiere ihn ganz, von `ORC12-` bis zum letzten Zeichen. Schon ein falsches Zeichen genügt, und er gilt nicht.

**Warum höre ich keine gemischte Musik?** Sie braucht beide Spiele im Hub.
