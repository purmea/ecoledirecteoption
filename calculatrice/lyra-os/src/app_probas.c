// Lyra : application Probabilités (lois, calcul de probabilités et de quantiles).
#include "compat.h"

#include <math.h>
#include <string.h>

#include "lyra.h"
#include "proba.h"
#include "widgets.h"
#include "work.h"

typedef struct {
  int screen;  // 0 : choix de la loi, 1 : paramètres, 2 : calcul
  int law, lsel, ltop;
  double par[3];
  int psel, ptop;
  int kind;  // 0 : P(X ≤ a), 1 : P(a ≤ X ≤ b), 2 : P(X ≥ a), 3 : P(X = a)
  double a, b;
  int csel, ctop;
} prob_state_t;
#define PS ((prob_state_t *)g_app.c)

#define GRAPH_Y1 148

static const char *const KINDS[] = {"P(X \xe2\x89\xa4 a)", "P(a \xe2\x89\xa4 X \xe2\x89\xa4 b)", "P(X \xe2\x89\xa5 a)", "P(X = a)"};

static void title(void) { status_bar("PROBABILIT" E_MAJ_AIGU "S"); }

/* ---------- choix de la loi ---------- */

static void law_row(int i, char *label, char *value, void *ctx) {
  strcpy(label, LAWS[i].name);
  strcpy(value, LAWS[i].notation);
}

static void draw_laws(void) {
  title();
  content_clear(SB_H);
  text("Choisir une loi", 12, SB_H + 4, false, C_MUTED, C_BG2);
  list_draw(SB_H + 22, SCR_H - 4, L_COUNT, PS->lsel, &PS->ltop, law_row, 0, true);
}

/* ---------- paramètres ---------- */

static void par_row(int i, char *label, char *value, void *ctx) {
  const law_t *L = &LAWS[PS->law];
  if (i < L->np) {
    strcpy(label, L->pname[i]);
    fmt_num(PS->par[i], value, 10);
  } else {
    strcpy(label, "Calculer");
    strcpy(value, ">");
  }
}

static void draw_params(void) {
  title();
  content_clear(SB_H);
  const law_t *L = &LAWS[PS->law];
  char b[64];
  snprintf(b, sizeof b, "Loi %s %s", L->name, L->notation);
  text(b, 12, SB_H + 4, false, C_MUTED, C_BG2);
  list_draw(SB_H + 22, SCR_H - 22, L->np + 1, PS->psel, &PS->ptop, par_row, 0, true);
  hint("OK : modifier un param" E_GRAVE "tre", C_BG2);
}

/* ---------- calcul ---------- */

static double result(void) {
  int l = PS->law;
  double *p = PS->par;
  bool disc = LAWS[l].discrete;
  switch (PS->kind) {
    case 0: return law_cdf(l, p, PS->a);
    case 1: {
      if (PS->b < PS->a) return 0;
      double lo = disc ? law_cdf(l, p, ceil(PS->a) - 1) : law_cdf(l, p, PS->a);
      return law_cdf(l, p, PS->b) - lo;
    }
    case 2: return disc ? 1 - law_cdf(l, p, ceil(PS->a) - 1) : 1 - law_cdf(l, p, PS->a);
    default: return law_pdf(l, p, PS->a);
  }
}

static bool in_region(double x) {
  switch (PS->kind) {
    case 0: return x <= PS->a;
    case 1: return x >= PS->a && x <= PS->b;
    case 2: return x >= PS->a;
    default: return x == PS->a;
  }
}

static int nrows(void) { return PS->kind == 1 ? 4 : 3; }

static void calc_row(int i, char *label, char *value, void *ctx) {
  char a[24], b[24];
  fmt_num(PS->a, a, 6);
  fmt_num(PS->b, b, 6);
  if (i == 0) {
    strcpy(label, "Calcul");
    strcpy(value, KINDS[PS->kind]);
    return;
  }
  if (i == 1) {
    strcpy(label, "a");
    fmt_num(PS->a, value, 10);
    return;
  }
  if (i == 2 && PS->kind == 1) {
    strcpy(label, "b");
    fmt_num(PS->b, value, 10);
    return;
  }
  switch (PS->kind) {
    case 0: snprintf(label, 64, "P(X \xe2\x89\xa4 %s)", a); break;
    case 1: snprintf(label, 64, "P(%s \xe2\x89\xa4 X \xe2\x89\xa4 %s)", a, b); break;
    case 2: snprintf(label, 64, "P(X \xe2\x89\xa5 %s)", a); break;
    default: snprintf(label, 64, "P(X = %s)", a); break;
  }
  if (text_w(label, false) > 180) strcpy(label, KINDS[PS->kind]);
  fmt_num(result(), value, 10);
}

static double pdf_at(void *ctx, double x) { return law_pdf(PS->law, PS->par, x); }

static void draw_graph(void) {
  int l = PS->law;
  double *p = PS->par;
  plot_t pl;
  law_range(l, p, &pl.xmin, &pl.xmax);
  pl.y0 = SB_H;
  pl.y1 = GRAPH_Y1;
  double top = 0;
  if (LAWS[l].discrete) {
    for (double k = ceil(pl.xmin); k <= pl.xmax; k++) {
      double v = law_pdf(l, p, k);
      if (v > top) top = v;
    }
  } else {
    // densité maximale, sans les valeurs infinies au bord
    double v[SCR_W];
    int n = 0;
    for (int i = 0; i < SCR_W; i += 2) {
      double y = law_pdf(l, p, pl.xmin + i * (pl.xmax - pl.xmin) / (SCR_W - 1));
      if (isfinite(y)) v[n++] = y;
    }
    for (int i = 0; i < n; i++)
      if (v[i] > top) top = v[i];
    if (l == L_CHI2 || l == L_FISHER) {
      // pic infini en 0 : on se limite à un niveau raisonnable
      double s = 0;
      for (int i = 0; i < n; i++) s += v[i];
      if (n && top > 8 * s / n) top = 8 * s / n;
    }
  }
  if (!(top > 0)) top = 1;
  pl.ymin = -top * 0.2;
  pl.ymax = top * 1.15;
  pl_frame(&pl, false);
  ui_clip(0, pl.y0, SCR_W, pl.y1 - pl.y0);
  int y0 = pl_y(&pl, 0);
  if (LAWS[l].discrete) {
    double unit = (SCR_W - 1) / (pl.xmax - pl.xmin);
    int w = (int)(unit * 0.7);
    if (w < 1) w = 1;
    if (w > 18) w = 18;
    double step = 1;
    if (unit < 1) step = ceil(1 / unit);  // trop de barres : une sur `step`
    for (double k = ceil(pl.xmin); k <= pl.xmax; k += step) {
      double v = law_pdf(l, p, k);
      if (v <= 0) continue;
      int x = pl_x(&pl, k) - w / 2, y = pl_y(&pl, v);
      fill(x, y, w, y0 - y, in_region(k) ? C_ACC : C_AXIS);
    }
  } else {
    for (int px = 0; px < SCR_W; px++) {
      double x = pl_xv(&pl, px);
      if (!in_region(x)) continue;
      double v = law_pdf(l, p, x);
      if (!isfinite(v)) v = pl.ymax;
      int y = pl_y(&pl, v);
      if (y < y0) fill(px, y, 1, y0 - y, C_ACC_L);
    }
    pl_curve(&pl, pdf_at, 0, C_ACC_D);
  }
  ui_noclip();
  char b[64], v1[24], v2[24], v3[24];
  fmt_num(p[0], v1, 5);
  fmt_num(p[1], v2, 5);
  fmt_num(p[2], v3, 5);
  const law_t *L = &LAWS[l];
  if (L->np == 1) snprintf(b, sizeof b, "%s  %s = %s", L->name, L->pname[0], v1);
  else if (L->np == 2) snprintf(b, sizeof b, "%s  %s = %s, %s = %s", L->name, L->pname[0], v1, L->pname[1], v2);
  else snprintf(b, sizeof b, "%s  N=%s K=%s n=%s", L->name, v1, v2, v3);
  text(b, 6, SB_H + 3, false, C_MUTED, C_WHITE);
}

static void draw_calc(void) {
  title();
  draw_graph();
  content_clear(GRAPH_Y1);
  fill(0, GRAPH_Y1, SCR_W, 1, C_LINE);
  list_draw(GRAPH_Y1 + 4, SCR_H - 2, nrows(), PS->csel, &PS->ctop, calc_row, 0, false);
}

static void redraw(void) {
  if (PS->screen == 0) draw_laws();
  else if (PS->screen == 1) draw_params();
  else draw_calc();
}

// Arrondit un quantile calculé par dichotomie (10 chiffres, 0 si négligeable)
static double tidy(double v) {
  double lo, hi;
  law_range(PS->law, PS->par, &lo, &hi);
  if (fabs(v) < (hi - lo) * 1e-10) return 0;
  char b[32];
  fmt_num(v, b, 10);
  double r = eval_text(b);
  return isfinite(r) ? r : v;
}

// Modification d'une ligne de l'écran de calcul
static void edit_calc(void) {
  int r = PS->csel;
  if (r == 0) {
    int n = LAWS[PS->law].discrete ? 4 : 3;
    int k = menu("Calcul", KINDS, n, PS->kind);
    if (k >= 0) {
      PS->kind = k;
      if (k == 1 && PS->b < PS->a) PS->b = PS->a + 1;
    }
    return;
  }
  if (r == 1) {
    input_number("Valeur de a", "a=", &PS->a);
    return;
  }
  if (r == 2 && PS->kind == 1) {
    input_number("Valeur de b", "b=", &PS->b);
    return;
  }
  // Probabilité donnée : on cherche a
  if (PS->kind == 1 || PS->kind == 3) {
    message("Modifiez a ou b");
    return;
  }
  double q = result();
  if (!input_number("Probabilit" E_AIGU, "P=", &q)) return;
  if (q < 0 || q > 1) {
    message("Probabilit" E_AIGU " entre 0 et 1");
    return;
  }
  if (PS->kind == 0) {
    PS->a = tidy(law_inv(PS->law, PS->par, q));
  } else if (LAWS[PS->law].discrete) {
    // plus grand a tel que P(X ≥ a) ≥ q
    PS->a = law_inv(PS->law, PS->par, 1 - q);
    if (1 - law_cdf(PS->law, PS->par, PS->a - 1) < q - 1e-12) PS->a -= 1;
  } else {
    PS->a = tidy(law_inv(PS->law, PS->par, 1 - q));
  }
}

static void set_law(int l) {
  PS->law = l;
  for (int i = 0; i < 3; i++) PS->par[i] = LAWS[l].pdef[i];
  PS->psel = 0;
  PS->ptop = 0;
}

// Valeur de a raisonnable pour la loi choisie
static void default_a(void) {
  double lo, hi;
  law_range(PS->law, PS->par, &lo, &hi);
  double m = law_inv(PS->law, PS->par, 0.5);
  if (LAWS[PS->law].discrete) m = floor(m);
  if (!isfinite(m)) m = (lo + hi) / 2;
  m = tidy(m);
  PS->a = m;
  PS->b = LAWS[PS->law].discrete ? m + 2 : m + pl_step(hi - lo, 4);
  PS->kind = 0;
  PS->csel = 1;
}

void app_probas(void) {
  if (!app_load("probas", sizeof(prob_state_t))) set_law(L_BINOM);
  redraw();
  for (;;) {
    ev_t e = next_event(-1);
    if (PS->screen == 0) {
      if (list_nav(e, L_COUNT, &PS->lsel)) {
      } else if (e == K_OK || e == K_EXE || e == K_RIGHT) {
        if (PS->lsel != PS->law) set_law(PS->lsel);
        PS->screen = 1;
      } else if (e == K_BACK) {
        return;
      }
    } else if (PS->screen == 1) {
      int n = LAWS[PS->law].np + 1;
      if (list_nav(e, n, &PS->psel)) {
      } else if (e == K_BACK || e == K_LEFT) {
        PS->screen = 0;
      } else if (e == K_OK || e == K_EXE || e == K_RIGHT) {
        if (PS->psel < n - 1) {
          char t[40], lab[16];
          snprintf(t, sizeof t, "Param" E_GRAVE "tre %s", LAWS[PS->law].pname[PS->psel]);
          snprintf(lab, sizeof lab, "%s=", LAWS[PS->law].pname[PS->psel]);
          input_number(t, lab, &PS->par[PS->psel]);
          if (e == K_EXE && PS->psel < n - 1) PS->psel++;
        } else {
          const char *why;
          if (law_check(PS->law, PS->par, &why)) {
            default_a();
            PS->screen = 2;
          } else {
            message(why);
          }
        }
      }
    } else {
      if (list_nav(e, nrows(), &PS->csel)) {
      } else if (e == K_UP) {
      } else if (e == K_BACK) {
        PS->screen = 1;
      } else if (e == K_OK || e == K_EXE) {
        edit_calc();
      }
      if (PS->csel >= nrows()) PS->csel = nrows() - 1;
    }
    redraw();
  }
}
