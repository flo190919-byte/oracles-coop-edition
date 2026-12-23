#include "platform/log.h"
#include <SDL3/SDL.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <io.h>
#define pipe(p) _pipe(p, 65536, _O_BINARY | _O_NOINHERIT)
#define dup _dup
#define dup2 _dup2
#define read _read
#define write _write
#define close _close
#define fileno _fileno
#else
#include <unistd.h>
#endif

enum { LOG_MAX = 1 << 20 };     // a bigger one is put aside as log.old.txt when the program starts

static struct { FILE *file; char path[1200], folder[1024], home[1024]; int ends[2], terminal; SDL_Thread *thread; } L = {.terminal = -1};

static bool digit(char c) { return c >= '0' && c <= '9'; }

// "192.168.0.5" at s: how long it is, else 0.
static size_t address(const char *s) {
  size_t n = 0;
  for (int part = 0; part < 4; part++) {
    size_t from = n;
    while (digit(s[n]) && n - from < 3) n++;
    if (n == from || digit(s[n]) || (part < 3 && s[n++] != '.')) return 0;
  }
  return s[n] == '.' && digit(s[n + 1]) ? 0 : n;
}

void log_clean(const char *line, const char *folder, const char *home, char *out, size_t size) {
  size_t k = 0, f = folder ? strlen(folder) : 0, h = home ? strlen(home) : 0;
  char before = 0;
  while (*line && k + 24 < size) {
    size_t n;
    if (f > 3 && !strncmp(line, folder, f)) { k += (size_t)snprintf(out + k, size - k, "<Daten>/"); line += f; before = '/'; continue; }
    if (h > 3 && !strncmp(line, home, h)) { k += (size_t)snprintf(out + k, size - k, "<Benutzer>/"); line += h; before = '/'; continue; }
    if (!digit(before) && before != '.' && (n = address(line))) { k += (size_t)snprintf(out + k, size - k, "<Adresse>"); line += n; before = '>'; continue; }
    if (!strncmp(line, "lobby code ", 11)) {
      k += (size_t)snprintf(out + k, size - k, "lobby code <Code>");
      line += 11;
      line += strcspn(line, " \r\n");
      before = '>';
      continue;
    }
    before = out[k++] = *line++;
  }
  out[k] = 0;
}

static void store(const char *line) {
  char clean[1200], when[24];
  time_t now = time(NULL);
  strftime(when, sizeof when, "%H:%M:%S", localtime(&now));
  log_clean(line, L.folder, L.home, clean, sizeof clean);
  fprintf(L.file, "%s  %s\n", when, clean);
  fflush(L.file);
}

static int SDLCALL tee(void *data) {
  (void)data;
  char got[1024], line[1024];
  size_t n = 0;
  int r;
  while ((r = (int)read(L.ends[0], got, sizeof got)) > 0) {
    if (L.terminal >= 0 && write(L.terminal, got, (unsigned)r) < 0) L.terminal = -1;
    for (int i = 0; i < r; i++) {
      if (got[i] != '\n' && n + 1 < sizeof line) { if (got[i] != '\r') line[n++] = got[i]; continue; }
      line[n] = 0;
      if (n) store(line);
      n = 0;
      if (got[i] != '\n') line[n++] = got[i];
    }
  }
  line[n] = 0;
  if (n) store(line);
  return 0;
}

const char *log_path(void) { return L.file ? L.path : ""; }

bool log_begin(const char *folder, const char *what) {
  char old[1200];
  SDL_PathInfo info;
  if (L.file) return true;
  snprintf(L.folder, sizeof L.folder, "%s", folder);
  const char *home = SDL_GetUserFolder(SDL_FOLDER_HOME);
  snprintf(L.home, sizeof L.home, "%s", home ? home : "");
  snprintf(L.path, sizeof L.path, "%slog.txt", folder);
  snprintf(old, sizeof old, "%slog.old.txt", folder);
  if (SDL_GetPathInfo(L.path, &info) && info.size > LOG_MAX) { SDL_RemovePath(old); SDL_RenamePath(L.path, old); }
  L.file = fopen(L.path, "a");
  if (!L.file) { fprintf(stderr, "could not write %s\n", L.path); return false; }
  char when[40];
  time_t now = time(NULL);
  strftime(when, sizeof when, "%Y-%m-%d %H:%M:%S", localtime(&now));
  fprintf(L.file, "\n==== %s  %s ====\n", when, what);
  fflush(L.file);
#ifdef _WIN32
  if (fileno(stderr) < 0 && !freopen("NUL", "w", stderr)) return true;          // a window program has no stderr to begin with
#endif
  if (pipe(L.ends)) return true;
  fflush(stderr);
  L.terminal = dup(fileno(stderr));
  dup2(L.ends[1], fileno(stderr));
  close(L.ends[1]);
  setvbuf(stderr, NULL, _IONBF, 0);
  L.thread = SDL_CreateThread(tee, "log", NULL);
  atexit(log_end);
  return true;
}

void log_end(void) {
  if (!L.thread) return;
  fflush(stderr);
  if (L.terminal >= 0) { dup2(L.terminal, fileno(stderr)); }            // closes the pipe's end; what was in it still comes out
  else close(fileno(stderr));
  SDL_WaitThread(L.thread, NULL);
  L.thread = NULL;
  close(L.ends[0]);
  fclose(L.file);
  L.file = NULL;
}
