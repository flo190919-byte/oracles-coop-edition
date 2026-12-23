#pragma once
// For the backends of http_stream: bytes to lines.
#include <stdbool.h>
#include <stddef.h>
typedef struct { bool (*line)(void *ctx, const char *line); void *ctx; char text[1024]; size_t n; } HttpLines;
bool http_lines(HttpLines *l, const char *data, size_t n);
