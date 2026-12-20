// Lyra : quelques fonctions de la bibliothèque C absentes de celle du système.
#ifndef LYRA_COMPAT_H
#define LYRA_COMPAT_H

#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.7182818284590452354
#endif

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
static inline size_t lyra_strspn(const char *s, const char *accept) {
  size_t n = 0;
  while (s[n] && strchr(accept, s[n])) n++;
  return n;
}
static inline char *lyra_strstr(const char *s, const char *t) {
  size_t k = strlen(t);
  for (; *s; s++)
    if (!strncmp(s, t, k)) return (char *)s;
  return k ? NULL : (char *)s;
}
#undef strspn
#define strspn lyra_strspn
#undef strstr
#define strstr lyra_strstr

// Racine cubique (une étape de Newton corrige l'arrondi de pow)
static inline double lyra_cbrt(double x) {
  if (x == 0 || !isfinite(x)) return x;
  double a = fabs(x), y = pow(a, 1.0 / 3);
  y -= (y * y * y - a) / (3 * y * y);
  return x < 0 ? -y : y;
}
#undef cbrt
#define cbrt lyra_cbrt

#undef llround
#define llround lyra_llround
#undef lround
#define lround lyra_lround

#endif
