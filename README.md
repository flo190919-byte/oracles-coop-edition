# Oracle of Ages + Seasons: Co-op & Multiworld

**Two classic Zelda adventures, connected into one game, for one to three players.**
Native PC port · online co-op · a randomizer across both worlds · Windows & Linux

[**Download v1.0.1**](https://github.com/flo190919-byte/oracles-coop-edition/releases/latest) · [English](#english) · [Deutsch](#deutsch) · [Changelog](CHANGELOG.md) · License: [GPL-3.0](LICENSE)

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
| **Randomizer** | Solo, co-op or multiworld, across more than 300 places in the two games. |
| **Characters** | Play as Link, Nayru, Din, Farore, Zelda or Impa, and unlock four more. |
| **Reverse finale** | Play as an unlocked character, and somebody else is waiting in the last fight. |
| **Tracker** | Items, dungeons, keys and hints at a glance in the pause menu. |

### Screenshots

**Start hub with character preview, and the setup with an open lobby**

![Start hub and randomizer setup](docs/hub.png)

**The widescreen item menu: cross-world items from the other world on the right**

![Item menu with cross-world items](docs/inventory.png)

**Tile tracker and dungeon checklist**

![Tracker](docs/tracker.png)

### Getting started

You need your own ROMs of *Oracle of Ages* and *Oracle of Seasons*: the unmodified **European** versions (the USA versions work, too). The randomizer and travelling between the worlds need both.

**Windows**
1. Download `Oracles-Coop-v1.0.1-Windows.zip` from the [releases](https://github.com/flo190919-byte/oracles-coop-edition/releases/latest) and unpack it.
2. Start `Oracles.exe`. If Windows warns about an unknown program (the file is not signed), choose "More info", then "Run anyway".

**Linux and Steam Deck**
1. Download `Oracles-Coop-v1.0.1-Linux.zip` and unpack it (64-bit, glibc 2.35 or newer).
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
- The Switch Hook works on other players, too.
- **Shared boss fights:** one health bar in the same boss room, 1.75 times for two, 2.5 times for three. Can be switched off.
- **Boss health bar:** shows how much health a boss has left, alone, too. On or off in the setup.

**Three ways to play**
- **Normal game:** both games as they were, alone or together in one world.
- **Co-op randomizer:** the same shuffled worlds for everyone. What one player finds, all get.
- **Multiworld:** everyone has worlds of their own, and what you find may belong to anyone.

**A randomizer across both worlds**
- Shuffles chests, keys, shops and prices, gifts, minigames, essences, gasha nuts, dungeon entrances and final bosses, each with its own switch.
- Every seed can be finished. A `spoiler.txt` shows a way through. It is written when a run starts, into a folder of its own for each run:
  - Windows: `%APPDATA%\oracles-decomp\oracles\randomizer\<run>\spoiler.txt`
  - Linux: `~/.local/share/oracles-decomp/oracles/randomizer/<run>/spoiler.txt`
- **Cross-world items:** Switch Hook, Cane of Somaria and Seed Shooter in Holodrum, Magnetic Gloves, Slingshot and Roc's Cape in Labrynna, to the right of the item menu. If you like, the satchel, bombs, feather, bracelet and more are good for both worlds at once (shared inventory).
- **Travel:** Nayru (Vasu's shop and Lynna City in the past) and Din take Link to the other world, and so do the Harp of Ages in Holodrum and the Rod of Seasons in Labrynna.
- **Characters:** Link, Nayru, Din, Farore, Zelda and Impa at once; four secret characters to be unlocked. Only the looks change, and everybody sees them.
- **Reverse finale:** whoever plays as an unlocked character meets somebody else in the last fight.
- **Mods:** Lua mods from the `mods/` folder, switched on and off in the hub ([MODDING.md](MODDING.md)).
- **Companion flutes:** optionally three separate flutes for Ricky, Dimitri and Moosh in the pool; `Select` on the flute changes between the ones found.
- **Owl hints:** owl statues tell where important things lie. All players share the log.
- Presets, starting sword, intro skip, enemy damage 1x to 4x, faster enemies.

**Comfort**
- Start hub with a live lobby, for mouse, keyboard and controller
- A tile tracker for items and dungeons with a progress bar in the pause menu
- Travel between the worlds in Vasu's shop (or `F5`), the true finale in both directions
- Emergency warp, save states, widescreen, screen filters
- Before each new run the previous one is saved to `backup_previous/`.

The hub, the setup and the tracker are in German or English, as your game is. Some messages in the other menus are English only.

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

[DEVELOPMENT.md](DEVELOPMENT.md) explains the code, [MODDING.md](MODDING.md) the Lua mods. The original project's Android app, test ROMs, memory dumps and input recordings are not included here. Tests that need them are skipped.

### License

**[GNU General Public License, version 3](LICENSE)**, like the original project. Whoever passes the program on, changed or not, has to offer the source code under the same license. Licenses of the libraries used: [LICENSE-THIRD-PARTY.txt](LICENSE-THIRD-PARTY.txt). The randomizer's places and logic are based on [oracles-randomizer-ng](https://github.com/Stewmath/oracles-randomizer-ng).

This is an unofficial fan project with no connection to Nintendo or Capcom. *The Legend of Zelda* and the game titles belong to their owners. The repository and the downloads contain **no ROMs, graphics files or music** from the games; only the screenshots in `docs/` show the running program. What the program shows of them it reads at run time from your own ROMs. The program code recreates how the originals behave.

The original project and this extension were written largely with the help of AI.

---

## Deutsch

### Auf einen Blick

| | |
|---|---|
| **Koop zu dritt** | Gemeinsam online oder im Heimnetz spielen. Windows und Linux spielen zusammen. |
| **Meist ohne Portfreigabe** | Ein Lobby-Code genügt: UDP Hole Punching und UPnP verbinden die Spieler direkt. |
| **Beide Welten in einem Spiel** | Jederzeit zwischen Labrynna (*Ages*) und Holodrum (*Seasons*) reisen, mit Items, die in beiden Welten gehen. |
| **Randomizer** | Solo, Koop oder Multiworld, über mehr als 300 Fundorte in beiden Spielen. |
| **Charaktere** | Spiele als Link, Nayru, Din, Farore, Zelda oder Impa und schalte vier weitere frei. |
| **Finale andersherum** | Mit einer freigeschalteten Figur wartet im letzten Kampf jemand anderes auf dich. |
| **Tracker** | Items, Dungeons, Schlüssel und Hinweise auf einen Blick im Pausemenü. |

Die Screenshots stehen [oben im englischen Teil](#screenshots). Das Spiel selbst gibt es auf Deutsch und Englisch.

### Loslegen

Du brauchst deine eigenen ROMs von *Oracle of Ages* und *Oracle of Seasons*: die unveränderten **Europa-Fassungen** (die USA-Fassungen gehen auch). Für Randomizer und Weltenreise sind beide nötig.

**Windows**
1. `Oracles-Coop-v1.0.1-Windows.zip` bei den [Releases](https://github.com/flo190919-byte/oracles-coop-edition/releases/latest) herunterladen und entpacken.
2. `Oracles.exe` starten. Warnt Windows vor einem unbekannten Programm (die Datei ist nicht signiert): „Weitere Informationen“, dann „Trotzdem ausführen“.

**Linux und Steam Deck**
1. `Oracles-Coop-v1.0.1-Linux.zip` herunterladen und entpacken (64 Bit, glibc ab 2.35).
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
- Der Tauschhaken wirkt auch auf Mitspieler.
- **Gemeinsame Bosskämpfe:** ein geteilter Lebensbalken im selben Bossraum, 1,75-fach zu zweit, 2,5-fach zu dritt. Abschaltbar.
- **Boss-Lebensleiste:** zeigt auch allein, wie viel Leben ein Boss noch hat. Im Setup an oder aus.

**Drei Arten zu spielen**
- **Normales Spiel:** beide Spiele wie im Original, allein oder gemeinsam in einer Welt.
- **Koop-Randomizer:** dieselben gemischten Welten für alle. Was einer findet, bekommen alle.
- **Multiworld:** Jeder hat eigene Welten, und dein Fund kann jedem gehören.

**Randomizer über beide Welten**
- Mischt Truhen, Schlüssel, Läden und Preise, Geschenke, Minispiele, Essenzen, Gasha-Nüsse, Dungeon-Eingänge und Endbosse, jeweils einzeln schaltbar.
- Jeder Seed ist schaffbar. Eine `spoiler.txt` zeigt den Lösungsweg. Sie entsteht beim Start eines Durchgangs, in einem eigenen Ordner je Durchgang:
  - Windows: `%APPDATA%\oracles-decomp\oracles\randomizer\<Durchgang>\spoiler.txt`
  - Linux: `~/.local/share/oracles-decomp/oracles/randomizer/<Durchgang>/spoiler.txt`
- **Cross-Items:** Tauschhaken, Somaria-Stab und Blasrohr in Holodrum, Magnethandschuhe, Schleuder und Greifenmantel in Labrynna, rechts neben dem Item-Menü. Auf Wunsch gelten Saatbeutel, Bomben, Feder, Armband und mehr gleich für beide Welten (Gemeinsames Inventar).
- **Reisen:** Nayru (Vasus Laden und Lynna-Stadt in der Vergangenheit) und Din bringen Link in die andere Welt, ebenso die Harfe der Zeiten in Holodrum und der Stab der Jahreszeiten in Labrynna.
- **Charaktere:** Link, Nayru, Din, Farore, Zelda und Impa sofort, vier geheime Charaktere zum Freischalten. Nur das Aussehen ändert sich, alle Mitspieler sehen es.
- **Finale andersherum:** Wer eine freigeschaltete Figur spielt, trifft im letzten Kampf auf jemand anderen.
- **Mods:** Lua-Mods aus dem `mods/`-Ordner, im Hub ein- und ausschaltbar ([MODDING.md](MODDING.md)).
- **Begleiter-Flöten:** auf Wunsch drei einzelne Flöten für Ricky, Dimitri und Moosh im Pool; `Select` auf der Flöte wechselt zwischen den gefundenen.
- **Eulen-Hinweise:** Eulenstatuen verraten, wo wichtige Gegenstände liegen. Das Logbuch teilen alle Mitspieler.
- Presets, Start-Schwert, Intro überspringen, Gegner-Schaden 1x bis 4x, schnellere Gegner.

**Komfort**
- Start-Hub mit Lobby-Vorschau, Bedienung mit Maus, Tastatur und Controller
- Kachel-Tracker für Items und Dungeons mit Fortschrittsbalken im Pausemenü, Menüs auf Deutsch und Englisch
- Reise zwischen den Welten in Vasus Laden (oder `F5`), wahres Finale in beiden Richtungen
- Notfall-Warp, Speicherstände, Breitbild, Bildfilter
- Vor jedem neuen Lauf wird der vorherige nach `backup_previous/` gesichert.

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

Wie der Code aufgebaut ist, steht in [DEVELOPMENT.md](DEVELOPMENT.md) (englisch), Lua-Mods in [MODDING.md](MODDING.md). Android-App, Test-ROMs, Speicherauszüge und Eingabeaufzeichnungen des Originalprojekts sind hier nicht enthalten. Tests, die sie brauchen, werden übersprungen.

### Lizenz

**[GNU General Public License, Version 3](LICENSE)**, wie das Originalprojekt. Wer das Programm weitergibt, auch verändert, muss den Quellcode unter derselben Lizenz anbieten. Lizenzen der verwendeten Bibliotheken: [LICENSE-THIRD-PARTY.txt](LICENSE-THIRD-PARTY.txt). Orte und Logik des Randomizers beruhen auf [oracles-randomizer-ng](https://github.com/Stewmath/oracles-randomizer-ng).

Dies ist ein inoffizielles Fanprojekt ohne Verbindung zu Nintendo oder Capcom. *The Legend of Zelda* und die Spieltitel gehören ihren Inhabern. Das Repository und die Downloads enthalten **keine ROMs, Grafikdateien oder Musik** aus den Spielen; nur die Screenshots in `docs/` zeigen das laufende Programm. Was das Programm davon zeigt, liest es zur Laufzeit aus deinen eigenen ROMs. Der Programmcode bildet das Verhalten der Originale nach.

Das Originalprojekt und diese Erweiterung wurden zu großen Teilen mit KI-Unterstützung geschrieben.
