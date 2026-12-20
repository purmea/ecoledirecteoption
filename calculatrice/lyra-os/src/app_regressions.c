// Lyra : application Régressions (nuages de points, modèles d'ajustement, prédictions).
#include "compat.h"

#include <math.h>
#include <string.h>

#include "lyra.h"
#include "widgets.h"
#include "work.h"

#define NS 3
#define NMOD 10

enum { M_AFF, M_PROP, M_QUAD, M_CUB, M_QUART, M_LOG, M_EXP, M_POW, M_LOGI, M_TRIG };

static const char *const MOD_NAME[NMOD] = {
    "Affine", "Proportionnelle", "Quadratique", "Cubique", "Quartique",
    "Logarithmique", "Exponentielle", "Puissance", "Logistique", "Trigonom" E_AIGU "trique"};
static const char *const MOD_EQ[NMOD] = {
    "y=a\xc2\xb7x+b", "y=a\xc2\xb7x", "y=a\xc2\xb7x\xc2\xb2+b\xc2\xb7x+c", "y=a\xc2\xb7x\xc2\xb3+b\xc2\xb7x\xc2\xb2+c\xc2\xb7x+d",
    "y=a\xc2\xb7x\xe2\x81\xb4+b\xc2\xb7x\xc2\xb3+c\xc2\xb7x\xc2\xb2+d\xc2\xb7x+e", "y=a+b\xc2\xb7ln(x)", "y=a\xc2\xb7" "e^(b\xc2\xb7x)",
    "y=a\xc2\xb7x^b", "y=c/(1+a\xc2\xb7" "e^(-b\xc2\xb7x))", "y=a\xc2\xb7sin(b\xc2\xb7x+c)+d"};
static const int MOD_NP[NMOD] = {2, 1, 3, 4, 5, 2, 2, 2, 3, 4};

typedef struct {
  series_t s[NS];
  int model[NS];
  int tab;
  bool on_tabs;
  int dc, dr, dfirst, dtop;
  int gser, gpt;
  bool on_curve;
  double gx;
  int csel, ctop;
} reg_state_t;
#define RS ((reg_state_t *)g_app.c)

static const char *const TABS[] = {"Donn" E_AIGU "es", "Graphique", "Calculs"};
static const char *const NAMES[] = {"X1", "Y1", "X2", "Y2", "X3", "Y3"};
static const char *const SNAMES[] = {"X1/Y1", "X2/Y2", "X3/Y3"};
static const color_t COLORS[NS] = {C_CORAL, C_INDIGO, RGB(0x0d, 0x9c, 0x8c)};

/* ---------- ajustements ---------- */

typedef struct {
  bool ok;
  const char *err;
  double c[5];  // coefficients a, b, c, d, e dans l'ordre de l'équation
  double r2;
} fit_t;

typedef struct {
  int n;
  double x[DT_MAX], y[DT_MAX];
} pts_t;

static void points(const series_t *s, pts_t *p) {
  p->n = 0;
  for (int i = 0; i < s->n; i++)
    if (dt_row_ok(s, i)) {
      p->x[p->n] = s->v[0][i];
      p->y[p->n] = s->v[1][i];
      p->n++;
    }
}

// Résolution de A·u = b (Gauss avec pivot partiel), A de taille m×m
static bool solve(double *A, double *b, int m) {
  for (int k = 0; k < m; k++) {
    int piv = k;
    for (int i = k + 1; i < m; i++)
      if (fabs(A[i * m + k]) > fabs(A[piv * m + k])) piv = i;
    if (fabs(A[piv * m + k]) < 1e-300) return false;
    if (piv != k) {
      for (int j = 0; j < m; j++) { double t = A[k * m + j]; A[k * m + j] = A[piv * m + j]; A[piv * m + j] = t; }
      double t = b[k]; b[k] = b[piv]; b[piv] = t;
    }
    for (int i = k + 1; i < m; i++) {
      double f = A[i * m + k] / A[k * m + k];
      for (int j = k; j < m; j++) A[i * m + j] -= f * A[k * m + j];
      b[i] -= f * b[k];
    }
  }
  for (int k = m - 1; k >= 0; k--) {
    double s = b[k];
    for (int j = k + 1; j < m; j++) s -= A[k * m + j] * b[j];
    b[k] = s / A[k * m + k];
  }
  return true;
}

// Moindres carrés polynomiaux ; coef[k] devant x^k
static bool polyfit(const double *x, const double *y, int n, int deg, double *coef) {
  int m = deg + 1;
  if (n < m) return false;
  // variable centrée réduite pour la stabilité : t = (x - mx) / sx
  double mx = 0, sx = 0;
  for (int i = 0; i < n; i++) mx += x[i];
  mx /= n;
  for (int i = 0; i < n; i++) sx += (x[i] - mx) * (x[i] - mx);
  sx = sqrt(sx / n);
  if (!(sx > 0)) return false;
  double A[25] = {0}, b[5] = {0};
  for (int i = 0; i < n; i++) {
    double t = (x[i] - mx) / sx, tp[9];
    tp[0] = 1;
    for (int k = 1; k < 9; k++) tp[k] = tp[k - 1] * t;
    for (int r = 0; r < m; r++) {
      b[r] += tp[r] * y[i];
      for (int c = 0; c < m; c++) A[r * m + c] += tp[r + c];
    }
  }
  if (!solve(A, b, m)) return false;
  // retour à x : Σ b_k ((x - mx)/sx)^k
  for (int k = 0; k < m; k++) coef[k] = 0;
  for (int k = 0; k < m; k++) {
    double f = b[k] / pow(sx, k), binom = 1;
    for (int j = 0; j <= k; j++) {
      // terme C(k,j) x^j (-mx)^(k-j)
      coef[j] += f * binom * pow(-mx, k - j);
      binom = binom * (k - j) / (j + 1);
    }
  }
  return true;
}

static double model_eval(int mod, const double *c, double x) {
  double ang = g_settings.angle ? M_PI / (g_settings.angle == ANG_GRAD ? 200 : 180) : 1;
  switch (mod) {
    case M_AFF: return c[0] * x + c[1];
    case M_PROP: return c[0] * x;
    case M_QUAD: return (c[0] * x + c[1]) * x + c[2];
    case M_CUB: return ((c[0] * x + c[1]) * x + c[2]) * x + c[3];
    case M_QUART: return (((c[0] * x + c[1]) * x + c[2]) * x + c[3]) * x + c[4];
    case M_LOG: return x > 0 ? c[0] + c[1] * log(x) : NAN;
    case M_EXP: return c[0] * exp(c[1] * x);
    case M_POW: return x > 0 ? c[0] * pow(x, c[1]) : NAN;
    case M_LOGI: return c[2] / (1 + c[0] * exp(-c[1] * x));
    case M_TRIG: return c[0] * sin((c[1] * x + c[2]) * ang) + c[3];
  }
  return NAN;
}

// Levenberg-Marquardt pour les modèles non linéaires (dérivées numériques)
static double sse(int mod, const double *c, const pts_t *p) {
  double s = 0;
  for (int i = 0; i < p->n; i++) {
    double e = p->y[i] - model_eval(mod, c, p->x[i]);
    s += e * e;
  }
  return isfinite(s) ? s : INFINITY;
}

static void lm(int mod, double *c, const pts_t *p) {
  int np = MOD_NP[mod];
  double lambda = 1e-3, cur = sse(mod, c, p);
  for (int it = 0; it < 200 && isfinite(cur); it++) {
    double JtJ[16] = {0}, Jtr[4] = {0};
    for (int i = 0; i < p->n; i++) {
      double f0 = model_eval(mod, c, p->x[i]), r = p->y[i] - f0, J[4];
      for (int k = 0; k < np; k++) {
        double h = 1e-7 * (fabs(c[k]) + 1e-7), save = c[k];
        c[k] = save + h;
        J[k] = (model_eval(mod, c, p->x[i]) - f0) / h;
        c[k] = save;
      }
      for (int a = 0; a < np; a++) {
        Jtr[a] += J[a] * r;
        for (int b = 0; b < np; b++) JtJ[a * np + b] += J[a] * J[b];
      }
    }
    bool better = false;
    for (int tries = 0; tries < 10 && !better; tries++) {
      double A[16], d[4], t[5];
      memcpy(A, JtJ, sizeof A);
      for (int a = 0; a < np; a++) A[a * np + a] *= 1 + lambda;
      memcpy(d, Jtr, sizeof d);
      if (!solve(A, d, np)) { lambda *= 10; continue; }
      for (int k = 0; k < np; k++) t[k] = c[k] + d[k];
      double s = sse(mod, t, p);
      if (s < cur) {
        bool small = cur - s < 1e-12 * (cur + 1e-300);
        memcpy(c, t, np * sizeof(double));
        cur = s;
        lambda /= 10;
        better = true;
        if (small) return;
      } else {
        lambda *= 10;
      }
    }
    if (!better) return;
  }
}

static double mean(const double *v, int n) {
  double s = 0;
  for (int i = 0; i < n; i++) s += v[i];
  return s / n;
}

static fit_t fit(int mod, const pts_t *p) {
  fit_t f;
  memset(&f, 0, sizeof f);
  int n = p->n;
  if (n < MOD_NP[mod] || n < 2) { f.err = "Pas assez de points"; return f; }
  double tx[DT_MAX], ty[DT_MAX], k[5];
  switch (mod) {
    case M_AFF: case M_QUAD: case M_CUB: case M_QUART: {
      int deg = mod == M_AFF ? 1 : mod - M_QUAD + 2;
      if (!polyfit(p->x, p->y, n, deg, k)) { f.err = "Ajustement impossible"; return f; }
      for (int i = 0; i <= deg; i++) f.c[i] = k[deg - i];
      break;
    }
    case M_PROP: {
      double sxy = 0, sxx = 0;
      for (int i = 0; i < n; i++) { sxy += p->x[i] * p->y[i]; sxx += p->x[i] * p->x[i]; }
      if (sxx == 0) { f.err = "Ajustement impossible"; return f; }
      f.c[0] = sxy / sxx;
      break;
    }
    case M_LOG: case M_EXP: case M_POW: {
      double sign = 1;
      if (mod != M_LOG && p->y[0] < 0) sign = -1;
      for (int i = 0; i < n; i++) {
        if ((mod != M_EXP && p->x[i] <= 0) || (mod != M_LOG && sign * p->y[i] <= 0)) {
          f.err = mod == M_LOG ? "Il faut x > 0" : mod == M_EXP ? "Les y doivent " E_GRAVE "tre de m" "e\xcc\x82" "me signe" : "Il faut x > 0 et y > 0";
          return f;
        }
        tx[i] = mod == M_EXP ? p->x[i] : log(p->x[i]);
        ty[i] = mod == M_LOG ? p->y[i] : log(sign * p->y[i]);
      }
      if (!polyfit(tx, ty, n, 1, k)) { f.err = "Ajustement impossible"; return f; }
      if (mod == M_LOG) { f.c[0] = k[0]; f.c[1] = k[1]; }
      else { f.c[0] = sign * exp(k[0]); f.c[1] = k[1]; }
      break;
    }
    case M_LOGI: {
      double ymax = p->y[0];
      for (int i = 1; i < n; i++) if (p->y[i] > ymax) ymax = p->y[i];
      if (!(ymax > 0)) { f.err = "Il faut des y positifs"; return f; }
      double c = ymax * 1.05;
      int m = 0;
      for (int i = 0; i < n; i++)
        if (p->y[i] > 0) { tx[m] = p->x[i]; ty[m] = log(c / p->y[i] - 1); m++; }
      if (m >= 2 && polyfit(tx, ty, m, 1, k)) { f.c[0] = exp(k[0]); f.c[1] = -k[1]; }
      else { f.c[0] = 1; f.c[1] = 1; }
      f.c[2] = c;
      lm(mod, f.c, p);
      break;
    }
    case M_TRIG: {
      double ymin = p->y[0], ymax = p->y[0], xmin = p->x[0], xmax = p->x[0];
      for (int i = 1; i < n; i++) {
        if (p->y[i] < ymin) ymin = p->y[i];
        if (p->y[i] > ymax) ymax = p->y[i];
        if (p->x[i] < xmin) xmin = p->x[i];
        if (p->x[i] > xmax) xmax = p->x[i];
      }
      double best = INFINITY, bc[4] = {0};
      double ang = g_settings.angle ? M_PI / (g_settings.angle == ANG_GRAD ? 200 : 180) : 1;
      for (int per = 1; per <= 8; per++) {
        for (int ph = 0; ph < 4; ph++) {
          double c[4] = {(ymax - ymin) / 2, 2 * M_PI * per / ((xmax - xmin) * 1.0) / ang, ph * M_PI / 2 / ang, mean(p->y, n)};
          if (!isfinite(c[1])) continue;
          lm(mod, c, p);
          double s = sse(mod, c, p);
          if (s < best) { best = s; memcpy(bc, c, sizeof bc); }
        }
      }
      if (!isfinite(best)) { f.err = "Ajustement impossible"; return f; }
      memcpy(f.c, bc, sizeof bc);
      if (f.c[0] < 0) { f.c[0] = -f.c[0]; f.c[2] += M_PI / ang; }
      break;
    }
  }
  for (int i = 0; i < MOD_NP[mod]; i++)
    if (!isfinite(f.c[i])) { f.err = "Ajustement impossible"; return f; }
  double my = mean(p->y, n), st = 0, sr = 0;
  for (int i = 0; i < n; i++) {
    double e = p->y[i] - model_eval(mod, f.c, p->x[i]);
    st += (p->y[i] - my) * (p->y[i] - my);
    sr += e * e;
  }
  f.r2 = st > 0 ? 1 - sr / st : NAN;
  f.ok = true;
  return f;
}

// Ajustement d'une série, mémorisé tant que ses données et son modèle ne changent pas
static uint32_t s_key[NS];
static bool s_has[NS];
static fit_t s_fit[NS];

static uint32_t series_key(int i) {
  const series_t *s = &RS->s[i];
  uint32_t h = 2166136261u ^ (uint32_t)RS->model[i] ^ ((uint32_t)g_settings.angle * 0x9e3779b9u);
  const unsigned char *b = (const unsigned char *)s->v[0];
  for (int k = 0; k < s->n; k++) {
    for (int c = 0; c < 2; c++) {
      b = (const unsigned char *)&s->v[c][k];
      for (int j = 0; j < 8; j++) h = (h ^ b[j]) * 16777619u;
    }
  }
  return h ^ (uint32_t)s->n;
}

static fit_t series_fit(int i) {
  uint32_t key = series_key(i);
  if (s_has[i] && s_key[i] == key) return s_fit[i];
  pts_t p;
  points(&RS->s[i], &p);
  s_fit[i] = fit(RS->model[i], &p);
  s_key[i] = key;
  s_has[i] = true;
  return s_fit[i];
}

/* ---------- écrans ---------- */

static void title(void) { status_bar("R" E_MAJ_AIGU "GRESSIONS"); }

static dtable_t table(void) {
  dtable_t t = {RS->s, NS, NAMES, COLORS, NAN, &RS->dc, &RS->dr, &RS->dfirst, &RS->dtop};
  return t;
}

static bool has_points(int i) {
  for (int k = 0; k < RS->s[i].n; k++)
    if (dt_row_ok(&RS->s[i], k)) return true;
  return false;
}

static void empty_note(void) {
  fill(0, CY, SCR_W, SCR_H - CY, C_WHITE);
  text_center("Aucun point", SCR_W / 2, CY + 80, true, C_MUTED, C_WHITE);
  text_center("Saisissez des valeurs dans l'onglet Donn" E_AIGU "es", SCR_W / 2, CY + 104, false, C_MUTED, C_WHITE);
}

typedef struct {
  int mod;
  fit_t f;
} curve_ctx_t;

static double curve_at(void *ctx, double x) {
  curve_ctx_t *c = ctx;
  return model_eval(c->mod, c->f.c, x);
}

#define GY0 (CY + 16)
#define GY1 (SCR_H - 20)

static void window(plot_t *pl) {
  double xlo = INFINITY, xhi = -INFINITY, ylo = INFINITY, yhi = -INFINITY;
  for (int i = 0; i < NS; i++)
    for (int k = 0; k < RS->s[i].n; k++) {
      if (!dt_row_ok(&RS->s[i], k)) continue;
      double x = RS->s[i].v[0][k], y = RS->s[i].v[1][k];
      if (x < xlo) xlo = x;
      if (x > xhi) xhi = x;
      if (y < ylo) ylo = y;
      if (y > yhi) yhi = y;
    }
  pl_fit(xlo, xhi, 0.12, &pl->xmin, &pl->xmax);
  pl_fit(ylo, yhi, 0.18, &pl->ymin, &pl->ymax);
  pl->y0 = GY0;
  pl->y1 = GY1;
}

static void coef_text(int mod, const fit_t *f, char *out, int max) {
  static const char *const L = "abcde";
  int k = 0;
  out[0] = 0;
  for (int i = 0; i < MOD_NP[mod] && k < max - 24; i++) {
    char v[24];
    fmt_num(f->c[i], v, 4);
    k += snprintf(out + k, max - k, "%s%c=%s", i ? " " : "", L[i], v);
  }
}

static void draw_graph(void) {
  if (RS->gser < 0 || RS->gser >= NS || !has_points(RS->gser)) {
    RS->gser = -1;
    for (int i = 0; i < NS; i++) if (has_points(i)) { RS->gser = i; break; }
  }
  if (RS->gser < 0) { empty_note(); return; }
  plot_t pl;
  window(&pl);
  pl_frame(&pl, true);
  ui_clip(0, pl.y0, SCR_W, pl.y1 - pl.y0);
  for (int i = 0; i < NS; i++) {
    if (!has_points(i)) continue;
    pts_t *p = (pts_t *)g_work.c;
    points(&RS->s[i], p);
    curve_ctx_t c = {RS->model[i], series_fit(i)};
    if (c.f.ok) pl_curve(&pl, curve_at, &c, COLORS[i]);
    for (int k = 0; k < p->n; k++) {
      int x = pl_x(&pl, p->x[k]), y = pl_y(&pl, p->y[k]);
      fill(x - 3, y, 7, 1, COLORS[i]);
      fill(x, y - 3, 1, 7, COLORS[i]);
      fill(x - 2, y - 1, 5, 3, COLORS[i]);
    }
  }
  // curseur
  int s = RS->gser;
  pts_t *p = (pts_t *)g_work.c;
  points(&RS->s[s], p);
  curve_ctx_t c = {RS->model[s], series_fit(s)};
  char l[64], vx[24], vy[24];
  if (RS->gpt >= p->n) RS->gpt = p->n - 1;
  if (RS->gpt < 0) RS->gpt = 0;
  double cxv, cyv;
  if (RS->on_curve && c.f.ok) {
    cxv = RS->gx;
    cyv = model_eval(c.mod, c.f.c, cxv);
  } else {
    RS->on_curve = false;
    cxv = p->x[RS->gpt];
    cyv = p->y[RS->gpt];
  }
  if (!RS->on_tabs) {
    int x = pl_x(&pl, cxv);
    for (int yy = pl.y0; yy < pl.y1; yy += 4) fill(x, yy, 1, 2, C_AXIS);
    if (isfinite(cyv)) {
      int y = pl_y(&pl, cyv);
      pl_dot(x, y, 4, COLORS[s]);
      pl_dot(x, y, 2, C_WHITE);
    }
  }
  ui_noclip();
  // équation en haut
  fill(0, CY, SCR_W, 16, C_WHITE);
  char eq[96];
  if (c.f.ok) {
    coef_text(c.mod, &c.f, eq, sizeof eq);
    char head[128];
    snprintf(head, sizeof head, "%s  %s", MOD_EQ[c.mod], eq);
    text(head, 4, CY + 1, false, COLORS[s], C_WHITE);
  } else {
    snprintf(eq, sizeof eq, "%s : %s", MOD_NAME[c.mod], c.f.err ? c.f.err : "");
    text(eq, 4, CY + 1, false, C_CORAL, C_WHITE);
  }
  fill(0, CY + 15, SCR_W, 1, C_LINE);
  fmt_num(cxv, vx, 7);
  fmt_num(cyv, vy, 7);
  snprintf(l, sizeof l, RS->on_curve ? "x=%s  y\xcc\x82=%s" : "x=%s  y=%s", vx, vy);
  pl_banner(GY1, l, SNAMES[s], C_INK);
}

/* ---------- calculs ---------- */

#define NCALC 19
static const char *const CLAB[NCALC] = {
    "Nombre de points", "Moyenne des x", "Moyenne des y", "\xce\xa3x", "\xce\xa3y", "\xce\xa3x\xc2\xb2", "\xce\xa3y\xc2\xb2",
    "\xce\xa3xy", E_MAJ_AIGU "cart type \xcf\x83x", E_MAJ_AIGU "cart type \xcf\x83y", "Covariance", "Coefficient r",
    "Mod" E_GRAVE "le", "a", "b", "c", "d", "e", "R\xc2\xb2"};

typedef struct {
  int ns, idx[NS];
  double v[NS][12];
  fit_t f[NS];
} calc_ctx_t;

static void calc_cell(int row, int col, char *label, char *value, void *vctx) {
  calc_ctx_t *c = vctx;
  if (col < 0) { strcpy(label, CLAB[row]); return; }
  int s = c->idx[col], mod = RS->model[s];
  int w = c->ns == 1 ? 140 : 60;
  if (row < 12) { fmt_fit(c->v[col][row], value, w); return; }
  if (row == 12) {
    strcpy(value, MOD_NAME[mod]);
    if (text_w(value, false) > w) value[w / FONT_SW] = 0;
    return;
  }
  const fit_t *f = &c->f[col];
  if (!f->ok) { if (row == 13) strcpy(value, "-"); return; }
  if (row < 18) {
    if (row - 13 < MOD_NP[mod]) fmt_fit(f->c[row - 13], value, w);
    return;
  }
  fmt_fit(f->r2, value, w);
}

static void draw_calc(void) {
  calc_ctx_t *c = (calc_ctx_t *)(g_work.c + sizeof(pts_t));
  c->ns = 0;
  const char *heads[NS];
  color_t cols[NS];
  for (int i = 0; i < NS; i++) {
    if (!has_points(i)) continue;
    pts_t *p = (pts_t *)g_work.c;
    points(&RS->s[i], p);
    int n = p->n, k = c->ns;
    double sx = 0, sy = 0, sxx = 0, syy = 0, sxy = 0;
    for (int j = 0; j < n; j++) {
      sx += p->x[j];
      sy += p->y[j];
      sxx += p->x[j] * p->x[j];
      syy += p->y[j] * p->y[j];
      sxy += p->x[j] * p->y[j];
    }
    double mx = sx / n, my = sy / n, vx = sxx / n - mx * mx, vy = syy / n - my * my, cov = sxy / n - mx * my;
    if (vx < 0) vx = 0;
    if (vy < 0) vy = 0;
    double vals[12] = {n, mx, my, sx, sy, sxx, syy, sxy, sqrt(vx), sqrt(vy), cov, vx > 0 && vy > 0 ? cov / sqrt(vx * vy) : NAN};
    memcpy(c->v[k], vals, sizeof vals);
    c->f[k] = series_fit(i);
    c->idx[k] = i;
    heads[k] = SNAMES[i];
    cols[k] = COLORS[i];
    c->ns++;
  }
  if (!c->ns) { empty_note(); return; }
  vtable_draw(CY, SCR_H, NCALC, c->ns, RS->on_tabs ? -1 : RS->csel, &RS->ctop, heads, cols, calc_cell, c);
}

static void redraw(void) {
  title();
  tabs(TABS, 3, RS->tab, RS->on_tabs);
  if (RS->tab == 0) {
    dtable_t t = table();
    dt_draw(&t, CY, !RS->on_tabs);
  } else if (RS->tab == 1) draw_graph();
  else draw_calc();
}

static void graph_menu(void) {
  if (RS->gser < 0) return;
  static const char *const items[] = {"Mod" E_GRAVE "le de r" E_AIGU "gression", "Pr" E_AIGU "diction : y" "\xcc\x82" " en x", "Coefficients et R\xc2\xb2"};
  int k = menu("R" E_AIGU "gression", items, 3, 0);
  int s = RS->gser;
  if (k == 0) {
    int m = menu("Mod" E_GRAVE "le", MOD_NAME, NMOD, RS->model[s]);
    if (m >= 0) RS->model[s] = m;
  } else if (k == 1) {
    double x = RS->on_curve ? RS->gx : RS->s[s].v[0][0];
    redraw();
    if (input_number("Pr" E_AIGU "diction", "x=", &x)) {
      RS->on_curve = true;
      RS->gx = x;
    }
  } else if (k == 2) {
    fit_t f = series_fit(s);
    char body[256], v[24];
    int n = snprintf(body, sizeof body, "%s\n%s\n", MOD_NAME[RS->model[s]], MOD_EQ[RS->model[s]]);
    if (!f.ok) snprintf(body + n, sizeof body - n, "%s", f.err);
    else {
      for (int i = 0; i < MOD_NP[RS->model[s]]; i++) {
        fmt_num(f.c[i], v, 10);
        n += snprintf(body + n, sizeof body - n, "%c = %s\n", "abcde"[i], v);
      }
      fmt_num(f.r2, v, 10);
      snprintf(body + n, sizeof body - n, "R\xc2\xb2 = %s", v);
    }
    redraw();
    info_box(SNAMES[s], body);
  }
}

void app_regressions(void) {
  app_load("regressions", sizeof(reg_state_t));
  RS->on_curve = false;
  redraw();
  for (;;) {
    ev_t e = next_event(-1);
    if (e == K_SHIFT || e == K_ALPHA || e == K_ALPHA_LOCK) { title(); continue; }
    if (RS->on_tabs) {
      if (e == K_LEFT && RS->tab > 0) RS->tab--;
      else if (e == K_RIGHT && RS->tab < 2) RS->tab++;
      else if (e == K_DOWN || e == K_OK || e == K_EXE) RS->on_tabs = false;
      else if (e == K_BACK) return;
      redraw();
      continue;
    }
    if (RS->tab == 0) {
      dtable_t t = table();
      int k = dt_key(&t, e, CY, redraw);
      if (k == DT_UP || (k == DT_IGNORED && e == K_BACK)) RS->on_tabs = true;
    } else if (RS->tab == 1) {
      if (e == K_LEFT || e == K_RIGHT) {
        if (RS->on_curve) {
          plot_t pl;
          window(&pl);
          RS->gx += (e == K_RIGHT ? 1 : -1) * pl_step(pl.xmax - pl.xmin, 60);
        } else if (RS->gser >= 0) {
          // point voisin dans l'ordre des abscisses
          pts_t *p = (pts_t *)g_work.c;
          points(&RS->s[RS->gser], p);
          double cx = p->x[RS->gpt];
          int best = -1;
          for (int k = 0; k < p->n; k++) {
            if (k == RS->gpt) continue;
            bool ok = e == K_RIGHT ? (p->x[k] > cx || (p->x[k] == cx && k > RS->gpt)) : (p->x[k] < cx || (p->x[k] == cx && k < RS->gpt));
            if (!ok) continue;
            if (best < 0 || (e == K_RIGHT ? p->x[k] < p->x[best] : p->x[k] > p->x[best])) best = k;
          }
          if (best >= 0) RS->gpt = best;
        }
      } else if (e == K_UP || e == K_DOWN) {
        int i = RS->gser;
        do i += e == K_DOWN ? 1 : -1;
        while (i >= 0 && i < NS && !has_points(i));
        if (i >= 0 && i < NS) { RS->gser = i; RS->gpt = 0; RS->on_curve = false; }
        else if (e == K_UP) RS->on_tabs = true;
      } else if (e == K_OK || e == K_EXE || e == K_TOOLBOX) {
        graph_menu();
      } else if (e == K_BACK) {
        if (RS->on_curve) RS->on_curve = false;
        else RS->on_tabs = true;
      }
    } else {
      if (!list_nav(e, NCALC, &RS->csel) && (e == K_UP || e == K_BACK)) RS->on_tabs = true;
    }
    redraw();
  }
}
