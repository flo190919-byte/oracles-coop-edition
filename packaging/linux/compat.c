// The number parsers glibc 2.38 renamed, by their old names, so the app also starts with older ones.
#include <stdarg.h>
#include <stddef.h>
#define OLD(ret, name, ...) extern ret old_##name(__VA_ARGS__) __asm__(#name)
OLD(long, strtol, const char *, char **, int);
OLD(long long, strtoll, const char *, char **, int);
OLD(unsigned long, strtoul, const char *, char **, int);
OLD(unsigned long long, strtoull, const char *, char **, int);
OLD(int, vsscanf, const char *, const char *, va_list);
OLD(int, vfscanf, void *, const char *, va_list);
long __isoc23_strtol(const char *s, char **e, int b) { return old_strtol(s, e, b); }
long long __isoc23_strtoll(const char *s, char **e, int b) { return old_strtoll(s, e, b); }
unsigned long __isoc23_strtoul(const char *s, char **e, int b) { return old_strtoul(s, e, b); }
unsigned long long __isoc23_strtoull(const char *s, char **e, int b) { return old_strtoull(s, e, b); }
int __isoc23_vsscanf(const char *s, const char *f, va_list a) { return old_vsscanf(s, f, a); }
int __isoc23_sscanf(const char *s, const char *f, ...) { va_list a; va_start(a, f); int n = old_vsscanf(s, f, a); va_end(a); return n; }
int __isoc23_fscanf(void *s, const char *f, ...) { va_list a; va_start(a, f); int n = old_vfscanf(s, f, a); va_end(a); return n; }
OLD(long, wcstol, const int *, int **, int);
long __isoc23_wcstol(const int *s, int **e, int b) { return old_wcstol(s, e, b); }
#include <stdlib.h>
#include <sys/random.h>
unsigned arc4random(void) { unsigned v; if (getrandom(&v, sizeof v, 0) != sizeof v) abort(); return v; }
__asm__(".symver first_fmod,fmod@GLIBC_2.2.5\n.symver first_fmodf,fmodf@GLIBC_2.2.5");
extern double first_fmod(double, double);
extern float first_fmodf(float, float);
double __wrap_fmod(double a, double b) { return first_fmod(a, b); }
float __wrap_fmodf(float a, float b) { return first_fmodf(a, b); }
