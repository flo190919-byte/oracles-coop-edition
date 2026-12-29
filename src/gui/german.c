// The pages that came with the program are written in English. This is what they say in German: looked up where a text is
// laid out, so a page need not know, and changes at once with the language.
#include "gui/widgets.h"
#include <string.h>

static const char *const words_[][2] = {
  // settings
  {"Settings", "Einstellungen"}, {"Language", "Sprache / Language"}, {"Sound", "Ton"}, {"Picture", "Bild"}, {"Play", "Spiel"}, {"About", "Über"}, {"Volume", "Lautstärke"},
  {"Low-health beep", "Warnton bei wenig Leben"}, {"Screen", "Bildfilter"}, {"Dual screen", "Zweiter Bildschirm"}, {"Swap screens", "Bildschirme tauschen"}, {"Scale", "Skalierung"},
  {"Widescreen", "Breitbild"}, {"Dim sides", "Ränder abdunkeln"}, {"Colours", "Farben"}, {"Fullscreen", "Vollbild"}, {"Fast text", "Schneller Text"}, {"Fast menus", "Schnelle Menüs"},
  {"Fast-forward", "Vorspulen"}, {"Quick swap", "Schnellwechsel"}, {"Holdable items", "Items auf Tasten"}, {"Extra item HUD", "Anzeige der Items"}, {"Item HUD layout", "Anordnung der Items"},
  {"Controls", "Steuerung"}, {"Pad button names", "Namen der Pad-Tasten"}, {"Save sync", "Spielstand-Abgleich"}, {"Portable", "Portabel"}, {"Copy error log", "Fehlerprotokoll kopieren"},
  {"On", "An"}, {"Off", "Aus"}, {"< Off >", "< Aus >"}, {"< Sharp >", "< Scharf >"}, {"< Lines >", "< Zeilen >"}, {"< Fill >", "< Füllend >"}, {"< Vivid >", "< Kräftig >"},
  {"< A/B only >", "< Nur A/B >"}, {"< Show all six >", "< Alle sechs >"}, {"< Top four only >", "< Nur die oberen vier >"}, {"< Status bar >", "< Statusleiste >"}, {"No error log", "Kein Protokoll"}, {"Off  >", "Aus  >"},
  // saves
  {"Resume", "Weiterspielen"}, {"Continue", "Fortsetzen"}, {"Slot 1", "Platz 1"}, {"Slot 2", "Platz 2"}, {"Slot 3", "Platz 3"}, {"Slot 4", "Platz 4"}, {"Slot 5", "Platz 5"}, {"Slot 6", "Platz 6"},
  {"Save files", "Spielstände"}, {"< Save files", "< Spielstände"}, {"Title screen", "Titelbild"}, {"Add ROM...", "ROM hinzufügen..."}, {"Not installed", "Nicht vorhanden"}, {"Empty", "Leer"}, {"Latest", "Neuester"},
  {"Transfer saves", "Spielstände übertragen"}, {"Import save...", "Spielstand einlesen..."}, {"Export save...", "Spielstand ausgeben..."}, {"Restore previous save...", "Vorigen Spielstand zurückholen..."},
  {"Transfer save states", "Speicherplätze übertragen"}, {"Import save state...", "Speicherplatz einlesen..."}, {"Export save state...", "Speicherplatz ausgeben..."}, {"Restore previous state...", "Vorigen Speicherplatz zurückholen..."},
  {"Save states", "Speicherplätze"}, {"More", "Mehr"}, {"New", "Neu"}, {"Download  >", "Herunterladen  >"}, {"Load state", "Laden"}, {"Save state", "Speichern"},
  {"Import into slot", "In Platz einlesen"}, {"Export from slot", "Aus Platz ausgeben"}, {"Restore previous state", "Vorigen Platz zurückholen"}, {"Saved", "Gespeichert"},
  // controls
  {"Keyboard", "Tastatur"}, {"Gamepad", "Controller"}, {"Movement", "Bewegung"}, {"Buttons", "Tasten"}, {"Extra items", "Weitere Items"}, {"Up", "Hoch"}, {"Down", "Runter"}, {"Left", "Links"}, {"Right", "Rechts"},
  {"Fast forward", "Vorspulen"}, {"Swap A/B", "A/B tauschen"}, {"Reset to defaults", "Zurücksetzen"}, {"Press a button or move a stick", "Taste drücken oder Stick bewegen"}, {"Press the key", "Taste drücken"},
  {"Button or stick...", "Taste oder Stick..."}, {"Press a key...", "Taste drücken..."},
  // what a key does, in the line of hints
  {"Back", "Zurück"}, {"back", "zurück"}, {"select", "wählen"}, {"change", "ändern"}, {"set", "festlegen"}, {"keep", "behalten"}, {"later", "später"},
  // sync
  {"Sync is on", "Der Abgleich ist an"}, {"Sync now", "Jetzt abgleichen"}, {"Create a code", "Code erstellen"}, {"Enter a code", "Code eingeben"}, {"Use another code", "Anderen Code nehmen"}, {"Turn off", "Ausschalten"},
  {"Show", "Zeigen"}, {"Hide", "Verbergen"}, {"Enter code", "Code eingeben"}, {"Connect", "Verbinden"}, {"Choose a save", "Spielstand wählen"}, {"Decide later", "Später entscheiden"}, {"Not there", "Nicht da"},
  {"Keep your saves and save states in step across your devices.", "Hält Spielstände und Speicherplätze auf deinen Geräten gleich."},
  {"Enter the same code on another device to share saves and save states.", "Gib denselben Code auf einem anderen Gerät ein, um Spielstände und Speicherplätze zu teilen."},
  {"Type the 16-digit code from your other device's Save sync page.", "Tippe den 16-stelligen Code von der Abgleich-Seite deines anderen Geräts ein."},
  {"Synced", "Abgeglichen"}, {"Sync failed", "Abgleich fehlgeschlagen"},
  // achievements, cheats, errors
  {"Pending", "Ausstehend"}, {"Earned", "Geschafft"}, {"Unavailable", "Nicht verfügbar"}, {"Locked", "Gesperrt"}, {"Achievements", "Erfolge"}, {"Sign out", "Abmelden"}, {"Retry", "Noch einmal"},
  {"Username", "Benutzername"}, {"Password", "Passwort"}, {"Sign in", "Anmelden"},
  {"Earn achievements in casual mode. Using a cheat pauses tracking for the rest of the session.", "Erfolge zählen im Normalmodus. Ein Cheat setzt das Zählen bis zum nächsten Start aus."},
  {"Take no damage", "Kein Schaden"}, {"Infinite rupees", "Unendlich Rubine"}, {"Infinite bombs", "Unendlich Bomben"}, {"Infinite seeds", "Unendlich Kerne"}, {"Choose Harp tune", "Harfenlied wählen"}, {"Selected", "Gewählt"},
  {"Game stopped", "Spiel angehalten"}, {"Create issue", "Fehler melden"}, {"Back to menu", "Zum Menü"}, {"Sorry this shouldn't have crashed", "Das hätte nicht passieren dürfen"},
  {"Please create an issue and attach the error log", "Bitte melde den Fehler und hänge das Protokoll an"}, {"The error log says what happened. It is in log.txt, too.", "Im Fehlerprotokoll steht, was passiert ist. Es liegt auch in log.txt."},
  {"Couldn't create a code", "Es ließ sich kein Code erstellen"}, {"Couldn't read an 8 KiB save", "Das ist kein Spielstand mit 8 KiB"}, {"Couldn't read the current save", "Der jetzige Spielstand ließ sich nicht lesen"},
  {"This save is already installed", "Dieser Spielstand ist schon da"}, {"Couldn't back up the current save", "Der jetzige Spielstand ließ sich nicht sichern"}, {"Couldn't replace the current save", "Der Spielstand ließ sich nicht ersetzen"},
  // choices, cheats and the state of the achievements
  {"Goron Dance assist", "Hilfe beim Goronentanz"}, {"Upgrade to Long Hook", "Langer Tauschhaken"}, {"Unlock all four seasons", "Alle vier Jahreszeiten"}, {"Infinite Ore Chunks", "Unendlich Erz"}, {"Upgrade to Roc's Cape", "Greifenmantel statt Feder"}, {"Need Harp", "Harfe fehlt"}, {"Need Switch Hook", "Tauschhaken fehlt"}, {"Upgraded", "Verbessert"}, {"Need Rod", "Stab fehlt"}, {"Unlocked", "Frei"}, {"Need Feather", "Feder fehlt"}, {"In game only", "Nur im Spiel"}, {"Choose", "Wählen"}, {"Apply", "Anwenden"}, {"Sharp", "Scharf"}, {"Lines", "Zeilen"}, {"Official mods", "Mitgelieferte Mods"}, {"Changes gameplay", "Ändert das Spiel"}, {"Overlay only", "Nur Anzeige"}, {"Restart the game from the main menu to apply changes.", "Starte das Spiel im Hauptmenü neu, damit es gilt."}, {"Installed mods", "Installierte Mods"}, {"Active", "Aktiv"}, {"Failed to load", "Ließ sich nicht laden"}, {"A/B only", "Nur A/B"}, {"Show all six", "Alle sechs"}, {"Top four only", "Nur die oberen vier"}, {"Status bar", "Statusleiste"}, {"Fill", "Füllen"}, {"Vivid", "Kräftig"}, {"No achievements available.", "Keine Erfolge vorhanden."}, {"Unsupported ROM.", "Dieses ROM wird nicht unterstützt."}, {"Start a game to track achievements.", "Starte ein Spiel, um Erfolge zu sammeln."}, {"Loading achievements...", "Erfolge werden geladen ..."}, {"Signing in...", "Anmeldung läuft ..."}, {"Could not load achievements.", "Die Erfolge ließen sich nicht laden."}, {"Sign in to RetroAchievements.", "Melde dich bei RetroAchievements an."},
};

Clay_String gui_german(Clay_String s) {
  if (menu_english || !s.length) return s;
  for (size_t i = 0; i < sizeof words_ / sizeof *words_; i++) {
    const char *from = words_[i][0], *to = words_[i][1];
    if (from[0] == s.chars[0] && strlen(from) == (size_t)s.length && !memcmp(from, s.chars, (size_t)s.length)) return (Clay_String){.length = (int32_t)strlen(to), .chars = to};
  }
  return s;
}
