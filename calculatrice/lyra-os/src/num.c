#include "compat.h"
#include "num.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "lyra.h"
#include "ui.h"

static int64_t gcd64(int64_t a, int64_t b) {
  if (a < 0) a = -a;
  if (b < 0) b = -b;
  while (b) {
    int64_t t = a % b;
    a = b;
    b = t;
  }
  return a;
}

num_t nerr(err_t e) {
  num_t r = {0};
  r.k = NK_ERR;
  r.err = e;
  return r;
}

num_t nd(double v) {
  num_t r = {0};
  r.k = NK_D;
  r.v = v;
  return r;
}

num_t nq(int64_t n, int64_t d) {
  if (d == 0) return nerr(ERR_UNDEF);
  if (n == INT64_MIN || d == INT64_MIN) return nd((double)n / (double)d);
  if (d < 0) { n = -n; d = -d; }
  int64_t g = gcd64(n, d);
  if (g > 1) { n /= g; d /= g; }
  num_t r = {0};
  r.k = NK_Q;
  r.n = n;
  r.d = d;
  return r;
}

num_t npi(int64_t n, int64_t d) {
  num_t r = nq(n, d);
  if (r.k != NK_Q) return r;
  if (r.n == 0) return r;
  r.k = NK_PI;
  return r;
}

num_t nsurd(int64_t n, int64_t d, int64_t rad) {
  if (rad < 0) return nerr(ERR_NONREAL);
  if (rad == 0 || n == 0) return nq(0, 1);
  if (rad > 1000000000000LL) return nd((double)n / (double)d * sqrt((double)rad));
  int64_t k = 1;
  for (int64_t i = 2; i * i <= rad; i++) {
    while (rad % (i * i) == 0) {
      rad /= i * i;
      k *= i;
    }
  }
  int64_t nn;
  if (__builtin_mul_overflow(n, k, &nn)) return nd((double)n * (double)k / (double)d * sqrt((double)rad));
  num_t r = nq(nn, d);
  if (r.k != NK_Q || rad == 1) return r;
  r.k = NK_SURD;
  r.r = rad;
  return r;
}

double ntod(num_t a) {
  switch (a.k) {
    case NK_Q: return (double)a.n / (double)a.d;
    case NK_SURD: return (double)a.n / (double)a.d * sqrt((double)a.r);
    case NK_PI: return (double)a.n / (double)a.d * M_PI;
    case NK_D: return a.v;
    default: return NAN;
  }
}

bool nzero(num_t a) {
  if (a.k == NK_Q) return a.n == 0;
  if (a.k == NK_D) return a.v == 0;
  return false;
}

bool nint(num_t a, int64_t *out) {
  if (a.k == NK_Q && a.d == 1) {
    if (out) *out = a.n;
    return true;
  }
  return false;
}

num_t nfinish(num_t a) {
  if (a.k == NK_D && isnan(a.v)) return nerr(ERR_UNDEF);
  return a;
}

num_t nneg(num_t a) {
  if (a.k == NK_ERR) return a;
  if (a.k == NK_D) return nd(-a.v);
  if (a.n == INT64_MIN) return nd(-ntod(a));
  a.n = -a.n;
  return a;
}

// Fractions avec détection de dépassement
static bool qadd(int64_t an, int64_t ad, int64_t bn, int64_t bd, int64_t *rn, int64_t *rd) {
  int64_t g = gcd64(ad, bd), x, y, d;
  if (__builtin_mul_overflow(an, bd / g, &x)) return false;
  if (__builtin_mul_overflow(bn, ad / g, &y)) return false;
  if (__builtin_add_overflow(x, y, rn)) return false;
  if (__builtin_mul_overflow(ad / g, bd, &d)) return false;
  *rd = d;
  return true;
}
static bool qmul(int64_t an, int64_t ad, int64_t bn, int64_t bd, int64_t *rn, int64_t *rd) {
  int64_t g1 = gcd64(an, bd), g2 = gcd64(bn, ad);
  if (g1 == 0) g1 = 1;
  if (g2 == 0) g2 = 1;
  if (__builtin_mul_overflow(an / g1, bn / g2, rn)) return false;
  if (__builtin_mul_overflow(ad / g2, bd / g1, rd)) return false;
  return true;
}

num_t nadd(num_t a, num_t b) {
  if (a.k == NK_ERR) return a;
  if (b.k == NK_ERR) return b;
  if (a.k == NK_Q && a.n == 0) return b;
  if (b.k == NK_Q && b.n == 0) return a;
  bool same = a.k == b.k && a.k != NK_D && (a.k != NK_SURD || a.r == b.r);
  if (same) {
    int64_t n, d;
    if (qadd(a.n, a.d, b.n, b.d, &n, &d)) {
      num_t r = nq(n, d);
      if (r.k == NK_Q && r.n != 0) {
        r.k = a.k;
        r.r = a.r;
      }
      return r;
    }
  }
  return nfinish(nd(ntod(a) + ntod(b)));
}

num_t nsub(num_t a, num_t b) { return nadd(a, nneg(b)); }

num_t nmul(num_t a, num_t b) {
  if (a.k == NK_ERR) return a;
  if (b.k == NK_ERR) return b;
  if ((a.k == NK_Q && a.n == 0) || (b.k == NK_Q && b.n == 0)) return nq(0, 1);
  if (a.k != NK_D && b.k != NK_D) {
    if (a.k == NK_Q || b.k == NK_Q || (a.k == NK_SURD && b.k == NK_SURD)) {
      int64_t n, d;
      if (qmul(a.n, a.d, b.n, b.d, &n, &d)) {
        if (a.k == NK_Q && b.k == NK_Q) return nq(n, d);
        if (a.k == NK_SURD && b.k == NK_SURD) {
          int64_t rr;
          if (!__builtin_mul_overflow(a.r, b.r, &rr)) return nsurd(n, d, rr);
        } else {
          num_t o = a.k == NK_Q ? b : a;
          num_t r = nq(n, d);
          if (r.k == NK_Q && r.n != 0) {
            r.k = o.k;
            r.r = o.r;
          }
          return r;
        }
      }
    }
  }
  return nfinish(nd(ntod(a) * ntod(b)));
}

static num_t ninv(num_t a) {
  if (a.k == NK_ERR) return a;
  if (nzero(a)) return nerr(ERR_UNDEF);
  if (a.k == NK_Q) return nq(a.d, a.n);
  if (a.k == NK_SURD) {
    // 1/(q√r) = √r/(q·r)
    int64_t n;
    if (!__builtin_mul_overflow(a.n, a.r, &n)) {
      num_t r = nq(a.d, n);
      if (r.k == NK_Q) {
        r.k = NK_SURD;
        r.r = a.r;
      }
      return r;
    }
  }
  return nd(1.0 / ntod(a));
}

num_t ndiv(num_t a, num_t b) {
  if (a.k == NK_ERR) return a;
  if (b.k == NK_ERR) return b;
  if (nzero(b)) return nerr(ERR_UNDEF);
  if (a.k == NK_PI && b.k == NK_PI) {
    int64_t n, d;
    if (qmul(a.n, a.d, b.d, b.n, &n, &d)) return nq(n, d);
  }
  return nmul(a, ninv(b));
}

num_t nsqrt(num_t a) {
  if (a.k == NK_ERR) return a;
  if (a.k == NK_Q) {
    if (a.n < 0) return nerr(ERR_NONREAL);
    int64_t p;
    if (!__builtin_mul_overflow(a.n, a.d, &p)) return nsurd(1, a.d, p);
  }
  double v = ntod(a);
  if (v < 0) return nerr(ERR_NONREAL);
  return nd(sqrt(v));
}

static num_t pow_int(num_t a, int64_t e) {
  if (e == 0) {
    if (nzero(a)) return nerr(ERR_UNDEF);
    return nq(1, 1);
  }
  if (e < 0) {
    a = ninv(a);
    if (a.k == NK_ERR) return a;
    e = -e;
  }
  if (e > 4096) return nfinish(nd(pow(ntod(a), (double)e)));
  num_t r = nq(1, 1);
  while (e) {
    if (e & 1) r = nmul(r, a);
    e >>= 1;
    if (e) a = nmul(a, a);
  }
  return r;
}

num_t npow(num_t a, num_t b) {
  if (a.k == NK_ERR) return a;
  if (b.k == NK_ERR) return b;
  int64_t e;
  if (nint(b, &e) && a.k != NK_D) return pow_int(a, e);
  if (b.k == NK_Q && b.d == 2 && a.k == NK_Q && a.n >= 0) return pow_int(nsqrt(a), b.n);
  double x = ntod(a), y = ntod(b);
  if (x < 0) {
    // Racine impaire d'un nombre négatif : réelle
    if (b.k == NK_Q && (b.d & 1)) {
      double m = pow(-x, y);
      return nd((b.n & 1) ? -m : m);
    }
    if (floor(y) != y) return nerr(ERR_NONREAL);
  }
  if (x == 0 && y <= 0) return nerr(ERR_UNDEF);
  return nfinish(nd(pow(x, y)));
}

num_t nfact(num_t a) {
  int64_t n;
  if (a.k == NK_ERR) return a;
  if (!nint(a, &n) || n < 0) return nerr(ERR_DOMAIN);
  if (n <= 20) {
    int64_t f = 1;
    for (int64_t i = 2; i <= n; i++) f *= i;
    return nq(f, 1);
  }
  double f = 1;
  for (int64_t i = 2; i <= n && f < 1e308; i++) f *= (double)i;
  return nd(n > 170 ? INFINITY : f);
}

static double p10(int k) { return pow(10.0, (double)k); }

bool fmt_double(double v, char *out, int sig) {
  if (isnan(v)) { strcpy(out, "undef"); return false; }
  if (isinf(v)) { strcpy(out, v < 0 ? "-inf" : "inf"); return false; }
  if (v == 0) { strcpy(out, "0"); return true; }
  char *o = out;
  if (v < 0) { *o++ = '-'; v = -v; }
  int e = (int)floor(log10(v));
  long long lim = 1;
  for (int i = 0; i < sig; i++) lim *= 10;
  double scaled = v / p10(e - (sig - 1));
  long long m = llround(scaled);
  if (m >= lim) { e++; m = llround(v / p10(e - (sig - 1))); }
  if (m < lim / 10) { e--; m = llround(v / p10(e - (sig - 1))); }
  bool exact = fabs(scaled - (double)llround(scaled)) < 1e-6;
  char dg[24];
  int nd_ = 0;
  for (int i = sig - 1; i >= 0; i--) {
    dg[i] = (char)('0' + m % 10);
    m /= 10;
  }
  nd_ = sig;
  while (nd_ > 1 && dg[nd_ - 1] == '0') nd_--;
  if (e >= sig || e < -4) {
    *o++ = dg[0];
    if (nd_ > 1) {
      *o++ = '.';
      for (int i = 1; i < nd_; i++) *o++ = dg[i];
    }
    o += sprintf(o, "\xe1\xb4\x87%d", e);  // ᴇ
    *o = 0;
    return exact;
  }
  if (e >= 0) {
    for (int i = 0; i <= e; i++) *o++ = i < nd_ ? dg[i] : '0';
    if (nd_ > e + 1) {
      *o++ = '.';
      for (int i = e + 1; i < nd_; i++) *o++ = dg[i];
    }
  } else {
    *o++ = '0';
    *o++ = '.';
    for (int i = 0; i < -e - 1; i++) *o++ = '0';
    for (int i = 0; i < nd_; i++) *o++ = dg[i];
  }
  *o = 0;
  return exact;
}

// Écriture scientifique (mantisse entre 1 et 10) ou ingénieur (exposant multiple de 3)
static void fmt_exp(double v, char *out, int sig, bool eng) {
  if (isnan(v) || isinf(v) || v == 0) { fmt_double(v, out, sig); return; }
  char *o = out;
  if (v < 0) { *o++ = '-'; v = -v; }
  int e = (int)floor(log10(v));
  long long lim = 1;
  for (int i = 0; i < sig; i++) lim *= 10;
  long long m = llround(v / p10(e - (sig - 1)));
  if (m >= lim) { e++; m = llround(v / p10(e - (sig - 1))); }
  if (m < lim / 10) { e--; m = llround(v / p10(e - (sig - 1))); }
  char dg[24];
  for (int i = sig - 1; i >= 0; i--) { dg[i] = (char)('0' + m % 10); m /= 10; }
  int nd_ = sig;
  int lead = 1;
  if (eng) {
    int r = ((e % 3) + 3) % 3;
    lead = 1 + r;
    e -= r;
  }
  while (nd_ > lead && dg[nd_ - 1] == '0') nd_--;
  for (int i = 0; i < lead; i++) *o++ = i < sig ? dg[i] : '0';
  if (nd_ > lead) {
    *o++ = '.';
    for (int i = lead; i < nd_; i++) *o++ = dg[i];
  }
  if (e != 0 || !eng) o += sprintf(o, "\xe1\xb4\x87%d", e);
  *o = 0;
}

void fmt_result(double v, char *out) {
  int sig = g_settings.digits;
  if (sig < 1 || sig > 14) sig = 10;
  if (g_settings.display == DISP_SCI) fmt_exp(v, out, sig, false);
  else if (g_settings.display == DISP_ENG) fmt_exp(v, out, sig, true);
  else fmt_double(v, out, sig);
}

void num_linear(num_t a, char *out, int max) {
  char coef[48] = "";
  switch (a.k) {
    case NK_Q:
      if (a.d == 1) snprintf(out, max, "%lld", (long long)a.n);
      else snprintf(out, max, "%lld/%lld", (long long)a.n, (long long)a.d);
      return;
    case NK_SURD:
    case NK_PI:
      if (a.n == -1) strcpy(coef, "-");
      else if (a.n != 1) snprintf(coef, sizeof coef, "%lld", (long long)a.n);
      if (a.k == NK_SURD) {
        if (a.d == 1) snprintf(out, max, "%s\xe2\x88\x9a(%lld)", coef, (long long)a.r);
        else snprintf(out, max, "%s\xe2\x88\x9a(%lld)/%lld", coef, (long long)a.r, (long long)a.d);
      } else {
        if (a.d == 1) snprintf(out, max, "%s\xcf\x80", coef);
        else snprintf(out, max, "%s\xcf\x80/%lld", coef, (long long)a.d);
      }
      return;
    case NK_D: {
      char b[48];
      fmt_double(a.v, b, 10);
      snprintf(out, max, "%s", b);
      return;
    }
    default:
      out[0] = 0;
  }
}

const char *err_text(err_t e) {
  switch (e) {
    case ERR_SYNTAX: return "Erreur de syntaxe";
    case ERR_UNDEF: return "Non d" E_AIGU "fini";
    case ERR_NONREAL: return "Non r" E_AIGU "el";
    case ERR_DOMAIN: return "Hors du domaine";
    case ERR_X: return "x n'a pas de valeur ici";
    case ERR_VAR: return "Variable non d" E_AIGU "finie";
    case ERR_DIM: return "Dimensions incompatibles";
    case ERR_UNIT: return "Unit" E_AIGU "s incompatibles";
    case ERR_MEM: return "M" E_AIGU "moire insuffisante";
    case ERR_BIG: return "R" E_AIGU "sultat trop grand";
    default: return "Erreur";
  }
}
