// Lyra : quelques fonctions de la bibliothèque C absentes de celle du système.
#ifndef LYRA_COMPAT_H
#define LYRA_COMPAT_H

#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#ifndef INT64_MAX
#define INT64_MAX 0x7fffffffffffffffLL
#endif
#ifndef INT64_MIN
#define INT64_MIN (-INT64_MAX - 1)
#endif

// Formats acceptés : %s %c %d %lld et %%
int lyra_snprintf(char *buf, size_t n, const char *fmt, ...);
#undef snprintf
#define snprintf lyra_snprintf
#undef sprintf
#define sprintf(b, ...) lyra_snprintf(b, 4096, __VA_ARGS__)

static inline char *lyra_strcpy(char *d, const char *s) {
  memmove(d, s, strlen(s) + 1);
  return d;
}
static inline char *lyra_strncpy(char *d, const char *s, size_t n) {
  size_t i = 0;
  for (; i < n && s[i]; i++) d[i] = s[i];
  for (; i < n; i++) d[i] = 0;
  return d;
}
#undef strcpy
#define strcpy lyra_strcpy
#undef strncpy
#define strncpy lyra_strncpy

static inline long long lyra_llround(double x) { return (long long)round(x); }
static inline long lyra_lround(double x) { return (long)round(x); }
#undef llround
#define llround lyra_llround
#undef lround
#define lround lyra_lround

#endif
