// Lyra : mise en forme de texte (sous-ensemble de snprintf).
#include "compat.h"

static void put(char *buf, size_t n, size_t *k, char c) {
  if (*k + 1 < n) buf[*k] = c;
  (*k)++;
}

int lyra_snprintf(char *buf, size_t n, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  size_t k = 0;
  for (const char *p = fmt; *p; p++) {
    if (*p != '%') {
      put(buf, n, &k, *p);
      continue;
    }
    p++;
    if (*p == '%') {
      put(buf, n, &k, '%');
    } else if (*p == 's') {
      const char *s = va_arg(ap, const char *);
      while (s && *s) put(buf, n, &k, *s++);
    } else if (*p == 'c') {
      put(buf, n, &k, (char)va_arg(ap, int));
    } else if (*p == 'd' || (p[0] == 'l' && p[1] == 'l' && p[2] == 'd')) {
      long long v;
      if (*p == 'd') {
        v = va_arg(ap, int);
      } else {
        v = va_arg(ap, long long);
        p += 2;
      }
      char tmp[24];
      int t = 0;
      unsigned long long u = v < 0 ? (unsigned long long)(-(v + 1)) + 1 : (unsigned long long)v;
      do {
        tmp[t++] = (char)('0' + u % 10);
        u /= 10;
      } while (u);
      if (v < 0) put(buf, n, &k, '-');
      while (t) put(buf, n, &k, tmp[--t]);
    } else if (*p == 0) {
      break;
    }
  }
  if (n) buf[k < n ? k : n - 1] = 0;
  va_end(ap);
  return (int)k;
}
