// Lyra : application Finance (intérêts simples, intérêts composés et remboursements).
#include "compat.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "lyra.h"
#include "widgets.h"
#include "work.h"

/* Intérêts composés : convention des flux signés (ce qu'on reçoit est positif,
 * ce qu'on verse est négatif). Avec i le taux par versement et S = 1 si les
 * versements ont lieu en début de période :
 *   PV·(1+i)^N + Pmt·(1+i·S)·((1+i)^N − 1)/i + FV = 0 */
enum { T_N, T_I, T_PV, T_PMT, T_FV, T_PY, T_CY, T_COUNT };
enum { S_N, S_R, S_P, S_I, S_COUNT };

typedef struct {
  int screen;  // 0 : choix du calcul, 1 : inconnue, 2 : données, 3 : résultat
  int kind, ksel;  // 0 : intérêts simples, 1 : intérêts composés
  int unk, usel;
  int dsel, dtop, rtop;
  double tv[T_COUNT];
  bool begin;
  double si[S_COUNT];
  bool y365;
  double result;
  const char *err;
  bool init;
} fin_state_t;
#define FS ((fin_state_t *)g_app.c)

static const char *const T_SYM[T_COUNT] = {"N", "I%", "PV", "Pmt", "FV", "P/Y", "C/Y"};
static const char *const T_NAME[T_COUNT] = {
    "Nombre de versements", "Taux annuel (%)", "Valeur actuelle", "Versement p" E_AIGU "riodique",
    "Valeur future", "Versements par an", "Capitalisations par an"};
static const char *const S_SYM[S_COUNT] = {"n", "r%", "P", "I"};
static const char *const S_NAME[S_COUNT] = {"Nombre de jours", "Taux annuel (%)", "Capital", "Int" E_AIGU "r" E_ACIRC "ts"};

static void redraw(void);
static void title(void) { status_bar("FINANCE"); }

/* ---------- calculs ---------- */

static double period_rate(const double *v) {
  double cy = v[T_CY], py = v[T_PY];
  return pow(1 + v[T_I] / 100 / cy, cy / py) - 1;
}

// Valeur de l'équation des flux pour un taux par versement i
static double tvm_eq(const double *v, double i, bool begin) {
  double n = v[T_N];
  if (fabs(i) < 1e-12) return v[T_PV] + v[T_PMT] * n + v[T_FV];
  double g = pow(1 + i, n);
  return v[T_PV] * g + v[T_PMT] * (1 + i * (begin ? 1 : 0)) * (g - 1) / i + v[T_FV];
}

static double solve_rate(const double *v, bool begin, const char **err) {
  // recherche d'un changement de signe, puis dichotomie
  double best = NAN, lo = -0.999, prev = tvm_eq(v, lo, begin);
  for (int k = 1; k <= 4000; k++) {
    double x = -0.999 + k * (2.0 / 4000), fx = tvm_eq(v, x, begin);
    if (isfinite(prev) && isfinite(fx) && (prev == 0 || prev * fx < 0)) {
      double a = lo, b = x, fa = prev;
      for (int it = 0; it < 200 && fa != 0; it++) {
        double m = (a + b) / 2, fm = tvm_eq(v, m, begin);
        if ((fm < 0) == (fa < 0)) { a = m; fa = fm; } else b = m;
      }
      double r = (a + b) / 2;
      if (!isfinite(best) || fabs(r) < fabs(best)) best = r;  // racine la plus proche de 0
    }
    lo = x;
    prev = fx;
  }
  if (!isfinite(best)) { *err = "Aucun taux ne convient"; return NAN; }
  double cy = v[T_CY], py = v[T_PY];
  return 100 * cy * (pow(1 + best, py / cy) - 1);
}

static double compute_tvm(const char **err) {
  double *v = FS->tv;
  bool b = FS->begin;
  if (FS->unk != T_PY && (v[T_PY] <= 0 || v[T_CY] <= 0)) { *err = "P/Y et C/Y doivent " E_GRAVE "tre positifs"; return NAN; }
  if (FS->unk == T_I) return solve_rate(v, b, err);
  double i = period_rate(v), n = v[T_N], s = 1 + i * (b ? 1 : 0);
  bool zero = fabs(i) < 1e-12;
  double g = pow(1 + i, n), a = zero ? n : (g - 1) / i;  // facteur d'annuité
  switch (FS->unk) {
    case T_FV: return -(v[T_PV] * g + v[T_PMT] * s * a);
    case T_PV: return -(v[T_FV] + v[T_PMT] * s * a) / g;
    case T_PMT:
      if (a == 0) { *err = "N doit " E_GRAVE "tre non nul"; return NAN; }
      return -(v[T_FV] + v[T_PV] * g) / (s * a);
    case T_N: {
      if (zero) {
        if (v[T_PMT] == 0) { *err = "Pmt doit " E_GRAVE "tre non nul"; return NAN; }
        return -(v[T_PV] + v[T_FV]) / v[T_PMT];
      }
      double num = v[T_PMT] * s - v[T_FV] * i, den = v[T_PMT] * s + v[T_PV] * i;
      if (den == 0 || num / den <= 0) { *err = "Pas de solution avec ces valeurs"; return NAN; }
      return log(num / den) / log(1 + i);
    }
  }
  return NAN;
}

static double compute_simple(const char **err) {
  double *v = FS->si, d = FS->y365 ? 365 : 360;
  switch (FS->unk) {
    case S_I: return v[S_P] * v[S_R] / 100 * v[S_N] / d;
    case S_P:
      if (v[S_R] * v[S_N] == 0) { *err = "r% et n doivent " E_GRAVE "tre non nuls"; return NAN; }
      return v[S_I] / (v[S_R] / 100 * v[S_N] / d);
    case S_R:
      if (v[S_P] * v[S_N] == 0) { *err = "P et n doivent " E_GRAVE "tre non nuls"; return NAN; }
      return 100 * v[S_I] / (v[S_P] * v[S_N] / d);
    case S_N:
      if (v[S_P] * v[S_R] == 0) { *err = "P et r% doivent " E_GRAVE "tre non nuls"; return NAN; }
      return v[S_I] * d / (v[S_P] * v[S_R] / 100);
  }
  return NAN;
}

/* ---------- écrans ---------- */

static int nvars(void) { return FS->kind ? T_COUNT : S_COUNT; }
static int nunknowns(void) { return FS->kind ? 5 : S_COUNT; }
static const char *sym(int k) { return FS->kind ? T_SYM[k] : S_SYM[k]; }
static const char *name(int k) { return FS->kind ? T_NAME[k] : S_NAME[k]; }
static double *val(int k) { return FS->kind ? &FS->tv[k] : &FS->si[k]; }

// Lignes de l'écran des données : variables connues, option, « Calculer »
static int data_rows(int *map) {
  int n = 0;
  for (int k = 0; k < nvars(); k++)
    if (k != FS->unk) map[n++] = k;
  map[n++] = 100;  // option
  map[n++] = 101;  // calculer
  return n;
}

static void kind_row(int i, char *label, char *value, void *ctx) {
  (void)ctx;
  static const char *const L[] = {"Int" E_AIGU "r" E_ACIRC "ts simples", "Int" E_AIGU "r" E_ACIRC "ts compos" E_AIGU "s"};
  strcpy(label, L[i]);
  value[0] = 0;
}

static void unk_row(int i, char *label, char *value, void *ctx) {
  (void)ctx;
  strcpy(label, sym(i));
  strcpy(value, name(i));
}

static void data_row(int i, char *label, char *value, void *ctx) {
  int k = ((int *)ctx)[i];
  if (k == 100) {
    if (FS->kind) {
      strcpy(label, "Versements");
      strcpy(value, FS->begin ? "en d" E_AIGU "but de p" E_AIGU "riode" : "en fin de p" E_AIGU "riode");
    } else {
      strcpy(label, "Ann" E_AIGU "e");
      strcpy(value, FS->y365 ? "365 jours" : "360 jours");
    }
    return;
  }
  if (k == 101) {
    snprintf(label, 64, "Calculer %s", sym(FS->unk));
    return;
  }
  snprintf(label, 64, "%s", name(k));
  char b[40];
  fmt_num(*val(k), b, 10);
  snprintf(value, 64, "%s = %s", sym(k), b);
}

static void draw_result(void) {
  content_clear(SB_H);
  int y = SB_H + 10;
  fill_round(10, y, SCR_W - 20, 62, 8, C_ACC);
  fill_round(12, y + 2, SCR_W - 24, 58, 7, C_WHITE);
  text(name(FS->unk), 22, y + 7, false, C_MUTED, C_WHITE);
  char b[64], v[40];
  if (FS->err) {
    text(FS->err, 22, y + 30, false, C_CORAL, C_WHITE);
  } else {
    fmt_num(FS->result, v, 10);
    snprintf(b, sizeof b, "%s = %s", sym(FS->unk), v);
    text(b, 22, y + 28, true, C_INK, C_WHITE);
  }
  int map[T_COUNT + 2];
  int n = data_rows(map) - 1;  // sans « Calculer »
  text("Donn" E_AIGU "es", 14, y + 70, false, C_ACC_D, C_BG2);
  list_draw(y + 88, SCR_H - 20, n, -1, &FS->rtop, data_row, map, false);
  hint("OK : modifier les donn" E_AIGU "es", C_BG2);
}

static void redraw(void) {
  title();
  if (FS->screen == 0) {
    content_clear(SB_H);
    text("Choisissez le type de calcul", 12, SB_H + 6, false, C_MUTED, C_BG2);
    list_draw(SB_H + 24, SCR_H - 20, 2, FS->ksel, &(int){0}, kind_row, NULL, true);
  } else if (FS->screen == 1) {
    content_clear(SB_H);
    text("Valeur " A_GRAVE " calculer", 12, SB_H + 6, false, C_MUTED, C_BG2);
    int top = 0;
    list_draw(SB_H + 24, SCR_H - 20, nunknowns(), FS->usel, &top, unk_row, NULL, true);
  } else if (FS->screen == 2) {
    content_clear(SB_H);
    char t[64];
    snprintf(t, sizeof t, "Donn" E_AIGU "es pour calculer %s", sym(FS->unk));
    text(t, 12, SB_H + 6, false, C_MUTED, C_BG2);
    int map[T_COUNT + 2];
    int n = data_rows(map);
    list_draw(SB_H + 24, SCR_H - 20, n, FS->dsel, &FS->dtop, data_row, map, false);
    hint("OK : modifier   EXE : calculer", C_BG2);
  } else {
    draw_result();
  }
}

static void compute(void) {
  FS->err = NULL;
  FS->result = FS->kind ? compute_tvm(&FS->err) : compute_simple(&FS->err);
  if (!FS->err && !isfinite(FS->result)) FS->err = "Calcul impossible avec ces valeurs";
  if (!FS->err) *val(FS->unk) = FS->result;
  FS->rtop = 0;
  FS->screen = 3;
}

static void data_key(ev_t e) {
  int map[T_COUNT + 2];
  int n = data_rows(map);
  if (list_nav(e, n, &FS->dsel)) return;
  if (e == K_BACK) { FS->screen = 1; return; }
  if (e == K_EXE) { compute(); return; }
  if (e != K_OK) return;
  int k = map[FS->dsel];
  if (k == 101) { compute(); return; }
  if (k == 100) {
    if (FS->kind) FS->begin = !FS->begin;
    else FS->y365 = !FS->y365;
    return;
  }
  char label[16];
  snprintf(label, sizeof label, "%s=", sym(k));
  input_number(name(k), label, val(k));
}

void app_finance(void) {
  if (!app_load("finance", sizeof(fin_state_t)) || !FS->init) {
    memset(FS, 0, sizeof *FS);
    FS->init = true;
    FS->ksel = 1;
    double t[T_COUNT] = {60, 4, 10000, 0, 0, 12, 12};
    memcpy(FS->tv, t, sizeof t);
    double s[S_COUNT] = {90, 3, 1500, 0};
    memcpy(FS->si, s, sizeof s);
    FS->unk = T_PMT;
    FS->usel = T_PMT;
  }
  if (FS->screen == 3) FS->screen = 2;
  redraw();
  for (;;) {
    ev_t e = next_event(-1);
    if (e == K_SHIFT || e == K_ALPHA || e == K_ALPHA_LOCK) { title(); continue; }
    if (FS->screen == 0) {
      if (list_nav(e, 2, &FS->ksel)) {
      } else if (e == K_BACK) return;
      else if (e == K_OK || e == K_EXE || e == K_RIGHT) {
        if (FS->kind != FS->ksel) {
          FS->kind = FS->ksel;
          FS->unk = FS->usel = FS->kind ? T_PMT : S_I;
        }
        FS->screen = 1;
      }
    } else if (FS->screen == 1) {
      if (list_nav(e, nunknowns(), &FS->usel)) {
      } else if (e == K_BACK || e == K_LEFT) FS->screen = 0;
      else if (e == K_OK || e == K_EXE || e == K_RIGHT) {
        FS->unk = FS->usel;
        FS->dsel = FS->dtop = 0;
        FS->screen = 2;
      }
    } else if (FS->screen == 2) {
      data_key(e);
    } else {
      if (e == K_OK || e == K_EXE || e == K_BACK || e == K_LEFT) FS->screen = 2;
      else if (e == K_UP && FS->rtop > 0) FS->rtop--;
      else if (e == K_DOWN) FS->rtop++;
    }
    redraw();
  }
}
