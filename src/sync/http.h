#pragma once
// A blocking HTTP(S) request with the platform's own TLS: libcurl loaded at run time (macOS, Linux),
// WinHTTP (Windows), HttpURLConnection through JNI (Android). Run it off the game's thread.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
  int status;                   // 0 when the request did not complete
  uint8_t *body;                // malloc'd, NUL-terminated beyond size
  size_t size;
  char headers[1024];           // "name: value\n" lines, names lower-case
  char error[128];
} HttpResponse;

// headers: "Name: value\n" lines (or NULL); body may be NULL.
bool http_request(const char *method, const char *url, const char *headers, const uint8_t *body, size_t size, HttpResponse *res);
// A GET that may take minutes (a release's file): gives up only when it stalls for 30 seconds.
bool http_download(const char *url, HttpResponse *res);
// A GET that stays open: line gets each line as it comes, without its end ("" as a sign of life), and ends it by returning false.
// Back when it ends or nothing has come for 60 seconds; true if the server answered with 200.
bool http_stream(const char *url, bool (*line)(void *ctx, const char *line), void *ctx);
void http_response_free(HttpResponse *res);
// A response header's value (name lower-case), or NULL.
const char *http_header(const HttpResponse *res, const char *name, char *out, size_t size);
bool http_available(void);
