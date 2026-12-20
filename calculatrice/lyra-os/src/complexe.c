// Lyra : calcul avec les nombres complexes (en décimal), pour l'application Calculs.
#include "compat.h"
#include "expr.h"

#include <math.h>

#define HALF(u) ((u) == 2 ? 200.0 : 180.0)

// « + 0.0 » : pas de zéro négatif (ln(−1) doit valoir iπ et non −iπ)
static cx_t C(double re, double im) { cx_t z = {re + 0.0, im + 0.0}; return z; }
static cx_t cadd(cx_t a, cx_t b) { return C(a.re + b.re, a.im + b.im); }
static cx_t csub(cx_t a, cx_t b) { return C(a.re - b.re, a.im - b.im); }
static cx_t cmul(cx_t a, cx_t b) { return C(a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re); }
static cx_t cscale(cx_t a, double k) { return C(a.re * k, a.im * k); }
static double cabs_(cx_t a) { return hypot(a.re, a.im); }

static bool cdiv(cx_t a, cx_t b, cx_t *r) {
  double d = b.re * b.re + b.im * b.im;
  if (d == 0) return false;
  *r = C((a.re * b.re + a.im * b.im) / d, (a.im * b.re - a.re * b.im) / d);
  return true;
}

static cx_t cexp_(cx_t a) {
  double m = exp(a.re);
  return C(m * cos(a.im), m * sin(a.im));
}

static bool clog_(cx_t a, cx_t *r) {
  if (a.re == 0 && a.im == 0) return false;
  *r = C(log(cabs_(a)), atan2(a.im, a.re));
  return true;
}

static cx_t csqrt_(cx_t a) {
  double m = cabs_(a);
  if (m == 0) return C(0, 0);
  double re = sqrt((m + a.re) / 2), im = sqrt((m - a.re) / 2);
  return C(re, a.im < 0 ? -im : im);
}

static bool cpow_(cx_t a, cx_t b, cx_t *r) {
  // exposant entier : produits successifs (plus précis)
  if (b.im == 0 && b.re == floor(b.re) && fabs(b.re) <= 64) {
    int k = (int)fabs(b.re);
    cx_t p = C(1, 0), x = a;
    while (k) {
      if (k & 1) p = cmul(p, x);
      x = cmul(x, x);
      k >>= 1;
    }
    if (b.re < 0) return cdiv(C(1, 0), p, r);
    *r = p;
    return true;
  }
  if (a.re == 0 && a.im == 0) {
    if (b.re > 0) { *r = C(0, 0); return true; }
    return false;
  }
  cx_t l;
  clog_(a, &l);
  *r = cexp_(cmul(b, l));
  return true;
}

static const cx_t I1 = {0, 1};

static cx_t csin_(cx_t a) { return C(sin(a.re) * cosh(a.im), cos(a.re) * sinh(a.im)); }
static cx_t ccos_(cx_t a) { return C(cos(a.re) * cosh(a.im), -sin(a.re) * sinh(a.im)); }

// asin z = −i·ln(iz + √(1 − z²))
static bool casin_(cx_t z, cx_t *r) {
  cx_t l;
  if (!clog_(cadd(cmul(I1, z), csqrt_(csub(C(1, 0), cmul(z, z)))), &l)) return false;
  *r = cmul(C(0, -1), l);
  return true;
}

// atan z = (i/2)·(ln(1 − iz) − ln(1 + iz))
static bool catan_(cx_t z, cx_t *r) {
  cx_t iz = cmul(I1, z), l1, l2;
  if (!clog_(csub(C(1, 0), iz), &l1) || !clog_(cadd(C(1, 0), iz), &l2)) return false;
  *r = cmul(C(0, 0.5), csub(l1, l2));
  return true;
}

static bool real(cx_t a) { return a.im == 0; }

static bool fn(const node_t *n, cx_t a, cx_t b, int deg, cx_t *r) {
  double toRad = deg ? M_PI / HALF(deg) : 1, fromRad = deg ? HALF(deg) / M_PI : 1;
  cx_t t, u;
  switch (n->f) {
    case F_SIN: *r = csin_(cscale(a, toRad)); return true;
    case F_COS: *r = ccos_(cscale(a, toRad)); return true;
    case F_TAN: return cdiv(csin_(cscale(a, toRad)), ccos_(cscale(a, toRad)), r);
    case F_ASIN:
      if (!casin_(a, &t)) return false;
      *r = cscale(t, fromRad);
      return true;
    case F_ACOS:  // acos = π/2 − asin
      if (!casin_(a, &t)) return false;
      *r = cscale(csub(C(M_PI / 2, 0), t), fromRad);
      return true;
    case F_ATAN:
      if (!catan_(a, &t)) return false;
      *r = cscale(t, fromRad);
      return true;
    case F_SINH: *r = cscale(csub(cexp_(a), cexp_(cscale(a, -1))), 0.5); return true;
    case F_COSH: *r = cscale(cadd(cexp_(a), cexp_(cscale(a, -1))), 0.5); return true;
    case F_TANH:
      return cdiv(csub(cexp_(a), cexp_(cscale(a, -1))), cadd(cexp_(a), cexp_(cscale(a, -1))), r);
    case F_LN: return clog_(a, r);
    case F_LOG:
      if (!clog_(a, &t)) return false;
      if (n->argc == 2) {
        if (!clog_(b, &u)) return false;
        return cdiv(t, u, r);
      }
      *r = cscale(t, 1 / log(10.0));
      return true;
    case F_EXP: *r = cexp_(a); return true;
    case F_ABS: *r = C(cabs_(a), 0); return true;
    case F_ROOT: {
      cx_t inv;
      if (!cdiv(C(1, 0), b, &inv)) return false;
      return cpow_(a, inv, r);
    }
    case F_RE: *r = C(a.re, 0); return true;
    case F_IM: *r = C(a.im, 0); return true;
    case F_CONJ: *r = C(a.re, -a.im); return true;
    case F_ARG:
      if (a.re == 0 && a.im == 0) return false;
      *r = C(atan2(a.im, a.re) * fromRad, 0);
      return true;
    default:  // fonctions réelles seulement (partie entière, arrondi, dénombrement…)
      return false;
  }
}

static bool ev(const node_t *n, cx_t ans, int deg, cx_t *out, int depth) {
  if (!n || depth > 60) return false;
  cx_t a = {0, 0}, b = {0, 0};
  switch (n->t) {
    case N_NUM: *out = C(ntod(n->v), 0); return true;
    case N_PI: *out = C(M_PI, 0); return true;
    case N_E: *out = C(M_E, 0); return true;
    case N_I: *out = I1; return true;
    case N_ANS: *out = ans; return true;
    case N_X: case N_SEQ: return false;
    default: break;
  }
  if (n->a && !ev(n->a, ans, deg, &a, depth + 1)) return false;
  if (n->b && !ev(n->b, ans, deg, &b, depth + 1)) return false;
  switch (n->t) {
    case N_NEG: *out = cscale(a, -1); return true;
    case N_ADD: *out = cadd(a, b); return true;
    case N_SUB: *out = csub(a, b); return true;
    case N_MUL: *out = cmul(a, b); return true;
    case N_DIV: return cdiv(a, b, out);
    case N_POW:
      if (n->a->t == N_E) { *out = cexp_(b); return true; }
      return cpow_(a, b, out);
    case N_SQRT: *out = csqrt_(a); return true;
    case N_FACT:
      if (!real(a) || a.re < 0 || a.re != floor(a.re) || a.re > 170) return false;
      *out = C(tgamma(a.re + 1), 0);
      return true;
    case N_FUNC:
      if (fn(n, a, b, deg, out)) return true;
      if (real(a) && real(b)) {  // repli sur le calcul réel
        num_t r = eval_exact(n, nd(ans.re), deg);
        if (r.k == NK_ERR) return false;
        *out = C(ntod(r), 0);
        return true;
      }
      return false;
    default: return false;
  }
}

bool eval_cx(const node_t *n, cx_t ans, int deg, cx_t *out) {
  if (!ev(n, ans, deg, out, 0)) return false;
  if (!isfinite(out->re) || !isfinite(out->im)) return false;
  // les erreurs d'arrondi minuscules sont effacées (ex. e^(iπ) = −1)
  double m = cabs_(*out);
  if (fabs(out->re) < 1e-13 * m) out->re = 0;
  if (fabs(out->im) < 1e-13 * m) out->im = 0;
  return true;
}

bool cx_call(const node_t *n, cx_t a, cx_t b, int deg, cx_t *r) {
  if (!fn(n, a, b, deg, r)) return false;
  return isfinite(r->re) && isfinite(r->im);
}
bool cx_power(cx_t a, cx_t b, cx_t *r) {
  if (!cpow_(a, b, r)) return false;
  return isfinite(r->re) && isfinite(r->im);
}
cx_t cx_sqrt(cx_t a) { return csqrt_(a); }
