// Lyra : lois de probabilité (densités, fonctions de répartition, quantiles).
#include "compat.h"
#include "proba.h"

#include <math.h>

#include "num.h"
#include "ui.h"

#define TINY 1e-300
#define EPS 1e-15

/* ---------- fonctions spéciales ---------- */

// Fraction continue de la bêta incomplète (méthode de Lentz)
static double beta_cf(double a, double b, double x) {
  double qab = a + b, qap = a + 1, qam = a - 1;
  double c = 1, d = 1 - qab * x / qap;
  if (fabs(d) < TINY) d = TINY;
  d = 1 / d;
  double h = d;
  for (int m = 1; m <= 400; m++) {
    int m2 = 2 * m;
    double aa = m * (b - m) * x / ((qam + m2) * (a + m2));
    d = 1 + aa * d;
    if (fabs(d) < TINY) d = TINY;
    c = 1 + aa / c;
    if (fabs(c) < TINY) c = TINY;
    d = 1 / d;
    h *= d * c;
    aa = -(a + m) * (qab + m) * x / ((a + m2) * (qap + m2));
    d = 1 + aa * d;
    if (fabs(d) < TINY) d = TINY;
    c = 1 + aa / c;
    if (fabs(c) < TINY) c = TINY;
    d = 1 / d;
    double del = d * c;
    h *= del;
    if (fabs(del - 1) < EPS) break;
  }
  return h;
}

double beta_inc(double a, double b, double x) {
  if (x <= 0) return 0;
  if (x >= 1) return 1;
  double lbt = lgamma(a + b) - lgamma(a) - lgamma(b) + a * log(x) + b * log(1 - x);
  double bt = exp(lbt);
  if (x < (a + 1) / (a + b + 2)) return bt * beta_cf(a, b, x) / a;
  return 1 - bt * beta_cf(b, a, 1 - x) / b;
}

double gamma_inc(double a, double x) {
  if (x <= 0) return 0;
  double lpre = -x + a * log(x) - lgamma(a);
  if (x < a + 1) {  // série
    double ap = a, del = 1 / a, sum = del;
    for (int n = 0; n < 1000; n++) {
      ap += 1;
      del *= x / ap;
      sum += del;
      if (fabs(del) < fabs(sum) * EPS) break;
    }
    double r = sum * exp(lpre);
    return r > 1 ? 1 : r;
  }
  // fraction continue pour le complément
  double b = x + 1 - a, c = 1 / TINY, d = 1 / b, h = d;
  for (int i = 1; i < 1000; i++) {
    double an = -i * (i - a);
    b += 2;
    d = an * d + b;
    if (fabs(d) < TINY) d = TINY;
    c = b + an / c;
    if (fabs(c) < TINY) c = TINY;
    d = 1 / d;
    double del = d * c;
    h *= del;
    if (fabs(del - 1) < EPS) break;
  }
  double r = 1 - exp(lpre) * h;
  return r < 0 ? 0 : r;
}

/* ---------- lois continues ---------- */

double normal_pdf(double x, double mu, double sigma) {
  double z = (x - mu) / sigma;
  return exp(-z * z / 2) / (sigma * sqrt(2 * M_PI));
}

double normal_cdf(double x, double mu, double sigma) {
  return 0.5 * erfc(-(x - mu) / (sigma * sqrt(2.0)));
}

double student_pdf(double t, double k) {
  return exp(lgamma((k + 1) / 2) - lgamma(k / 2) - (k + 1) / 2 * log(1 + t * t / k)) / sqrt(k * M_PI);
}

double student_cdf(double t, double k) {
  if (isinf(t)) return t > 0 ? 1 : 0;
  double ib = beta_inc(k / 2, 0.5, k / (k + t * t));
  return t >= 0 ? 1 - ib / 2 : ib / 2;
}

double chi2_pdf(double x, double k) {
  if (x < 0) return 0;
  if (x == 0) return k == 2 ? 0.5 : (k < 2 ? INFINITY : 0);
  return exp((k / 2 - 1) * log(x) - x / 2 - (k / 2) * log(2.0) - lgamma(k / 2));
}

double chi2_cdf(double x, double k) { return x <= 0 ? 0 : gamma_inc(k / 2, x / 2); }

double fisher_pdf(double x, double d1, double d2) {
  if (x < 0) return 0;
  if (x == 0) return d1 == 2 ? 1 : (d1 < 2 ? INFINITY : 0);
  double lb = lgamma(d1 / 2) + lgamma(d2 / 2) - lgamma((d1 + d2) / 2);
  return exp(0.5 * (d1 * log(d1 * x) + d2 * log(d2) - (d1 + d2) * log(d1 * x + d2)) - log(x) - lb);
}

double fisher_cdf(double x, double d1, double d2) {
  return x <= 0 ? 0 : beta_inc(d1 / 2, d2 / 2, d1 * x / (d1 * x + d2));
}

/* ---------- lois décrites par paramètres ---------- */

const law_t LAWS[L_COUNT] = {
    {"Binomiale", "B(n, p)", 2, {"n", "p"}, {20, 0.5}, true},
    {"Normale", "N(\xce\xbc, \xcf\x83)", 2, {"\xce\xbc", "\xcf\x83"}, {0, 1}, false},
    {"Student", "t(k)", 1, {"k"}, {1}, false},
    {"Khi deux", "\xcf\x87\xc2\xb2(k)", 1, {"k"}, {1}, false},
    {"Fisher", "F(d1, d2)", 2, {"d1", "d2"}, {1, 1}, false},
    {"Poisson", "P(\xce\xbb)", 1, {"\xce\xbb"}, {4}, true},
    {"G" E_AIGU "om" E_AIGU "trique", "G(p)", 1, {"p"}, {0.5}, true},
    {"Hyperg" E_AIGU "om" E_AIGU "trique", "H(N, K, n)", 3, {"N", "K", "n"}, {100, 60, 50}, true},
    {"Exponentielle", "E(\xce\xbb)", 1, {"\xce\xbb"}, {1}, false},
    {"Uniforme", "U(a, b)", 2, {"a", "b"}, {-1, 1}, false},
};

static bool isint(double v) { return v == floor(v) && fabs(v) < 1e9; }

bool law_check(int law, const double *p, const char **why) {
  *why = NULL;
  switch (law) {
    case L_BINOM:
      if (!isint(p[0]) || p[0] < 0 || p[0] > 100000) *why = "n : entier de 0 " A_GRAVE " 100000";
      else if (p[1] < 0 || p[1] > 1) *why = "p doit " E_GRAVE "tre entre 0 et 1";
      break;
    case L_NORMAL:
      if (!(p[1] > 0)) *why = "\xcf\x83 doit " E_GRAVE "tre positif";
      break;
    case L_STUDENT: case L_CHI2: case L_POISSON: case L_EXPO:
      if (!(p[0] > 0)) *why = "Le param" E_GRAVE "tre doit " E_GRAVE "tre positif";
      if (law == L_POISSON && p[0] > 10000) *why = "\xce\xbb : au plus 10000";
      break;
    case L_FISHER:
      if (!(p[0] > 0) || !(p[1] > 0)) *why = "d1 et d2 doivent " E_GRAVE "tre positifs";
      break;
    case L_GEOM:
      if (!(p[0] > 0) || p[0] > 1) *why = "p doit " E_GRAVE "tre dans ]0 ; 1]";
      break;
    case L_HYPER:
      if (!isint(p[0]) || !isint(p[1]) || !isint(p[2]) || p[0] < 1 || p[0] > 100000) *why = "N, K, n : entiers, N de 1 " A_GRAVE " 100000";
      else if (p[1] < 0 || p[1] > p[0] || p[2] < 0 || p[2] > p[0]) *why = "Il faut 0 \xe2\x89\xa4 K \xe2\x89\xa4 N et 0 \xe2\x89\xa4 n \xe2\x89\xa4 N";
      break;
    case L_UNIF:
      if (!(p[0] < p[1])) *why = "Il faut a < b";
      break;
  }
  return *why == NULL;
}

static double lchoose(double n, double k) { return lgamma(n + 1) - lgamma(k + 1) - lgamma(n - k + 1); }

double law_min(int law, const double *p) {
  switch (law) {
    case L_BINOM: case L_POISSON: return 0;
    case L_GEOM: return 1;
    case L_HYPER: { double m = p[2] - (p[0] - p[1]); return m > 0 ? m : 0; }
    case L_CHI2: case L_FISHER: case L_EXPO: return 0;
    case L_UNIF: return p[0];
    default: return -INFINITY;
  }
}

double law_max(int law, const double *p) {
  switch (law) {
    case L_BINOM: return p[0];
    case L_HYPER: return p[1] < p[2] ? p[1] : p[2];
    case L_UNIF: return p[1];
    default: return INFINITY;
  }
}

double law_pdf(int law, const double *p, double x) {
  if (LAWS[law].discrete) {
    if (x != floor(x) || x < law_min(law, p) || x > law_max(law, p)) return 0;
    double k = x;
    switch (law) {
      case L_BINOM: {
        double n = p[0], q = p[1];
        if (q == 0) return k == 0;
        if (q == 1) return k == n;
        return exp(lchoose(n, k) + k * log(q) + (n - k) * log(1 - q));
      }
      case L_POISSON: return exp(k * log(p[0]) - p[0] - lgamma(k + 1));
      case L_GEOM: return p[0] == 1 ? (k == 1) : exp((k - 1) * log(1 - p[0])) * p[0];
      case L_HYPER: return exp(lchoose(p[1], k) + lchoose(p[0] - p[1], p[2] - k) - lchoose(p[0], p[2]));
    }
    return 0;
  }
  switch (law) {
    case L_NORMAL: return normal_pdf(x, p[0], p[1]);
    case L_STUDENT: return student_pdf(x, p[0]);
    case L_CHI2: return chi2_pdf(x, p[0]);
    case L_FISHER: return fisher_pdf(x, p[0], p[1]);
    case L_EXPO: return x < 0 ? 0 : p[0] * exp(-p[0] * x);
    case L_UNIF: return x < p[0] || x > p[1] ? 0 : 1 / (p[1] - p[0]);
  }
  return 0;
}

double law_cdf(int law, const double *p, double x) {
  if (LAWS[law].discrete) {
    double lo = law_min(law, p), hi = law_max(law, p);
    if (x < lo) return 0;
    if (x >= hi) return 1;
    double k = floor(x);
    if (law == L_GEOM) return 1 - pow(1 - p[0], k);
    if (law == L_BINOM && p[1] > 0 && p[1] < 1 && k < p[0]) return 1 - beta_inc(k + 1, p[0] - k, p[1]);
    if (law == L_POISSON) return 1 - gamma_inc(k + 1, p[0]);
    double s = 0;
    for (double i = lo; i <= k; i++) s += law_pdf(law, p, i);
    return s > 1 ? 1 : s;
  }
  switch (law) {
    case L_NORMAL: return normal_cdf(x, p[0], p[1]);
    case L_STUDENT: return student_cdf(x, p[0]);
    case L_CHI2: return chi2_cdf(x, p[0]);
    case L_FISHER: return fisher_cdf(x, p[0], p[1]);
    case L_EXPO: return x <= 0 ? 0 : 1 - exp(-p[0] * x);
    case L_UNIF: return x <= p[0] ? 0 : x >= p[1] ? 1 : (x - p[0]) / (p[1] - p[0]);
  }
  return NAN;
}

double law_inv(int law, const double *p, double q) {
  if (!(q >= 0 && q <= 1)) return NAN;
  double lo = law_min(law, p), hi = law_max(law, p);
  if (LAWS[law].discrete) {
    if (q <= 0) return lo;
    // recherche par dichotomie sur les entiers
    double a = lo, b = isfinite(hi) ? hi : lo + 1;
    while (!isfinite(hi) && law_cdf(law, p, b) < q && b < 1e12) b = lo + (b - lo + 1) * 2;
    while (a < b) {
      double m = floor((a + b) / 2);
      if (law_cdf(law, p, m) >= q - 1e-13) b = m;
      else a = m + 1;
    }
    return a;
  }
  if (q <= 0) return lo;
  if (q >= 1) return hi;
  if (law == L_NORMAL || law == L_STUDENT) {
    double s = law == L_NORMAL ? p[1] : 1, c = law == L_NORMAL ? p[0] : 0;
    lo = c - s;
    hi = c + s;
    while (law_cdf(law, p, lo) > q && lo > -1e300) lo = c - (c - lo) * 2;
  } else if (!isfinite(hi)) {
    hi = lo + 1;
  }
  while (law_cdf(law, p, hi) < q && hi < 1e300) hi = lo + (hi - lo) * 2;
  for (int i = 0; i < 200; i++) {
    double m = (lo + hi) / 2;
    if (m == lo || m == hi) break;
    if (law_cdf(law, p, m) < q) lo = m;
    else hi = m;
  }
  return (lo + hi) / 2;
}

double normal_inv(double q, double mu, double sigma) {
  double p[2] = {mu, sigma};
  return law_inv(L_NORMAL, p, q);
}

double student_inv(double q, double k) {
  double p[1] = {k};
  return law_inv(L_STUDENT, p, q);
}

void law_range(int law, const double *p, double *a, double *b) {
  if (law == L_UNIF) {
    double w = p[1] - p[0];
    *a = p[0] - w * 0.25;
    *b = p[1] + w * 0.25;
    return;
  }
  double lo = law_inv(law, p, 0.0005), hi = law_inv(law, p, 0.9995);
  if (law == L_STUDENT) {
    if (lo < -8) lo = -8;
    if (hi > 8) hi = 8;
  }
  if (LAWS[law].discrete) {
    lo -= 1;
    hi += 1;
    if (hi - lo < 6) { lo -= 2; hi += 2; }
  } else {
    double w = hi - lo;
    if (law_min(law, p) == 0) lo = -w * 0.04;
    else lo -= w * 0.05;
    hi += w * 0.05;
  }
  *a = lo;
  *b = hi;
}
