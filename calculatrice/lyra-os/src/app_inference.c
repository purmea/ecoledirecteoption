// Lyra : application Inférence (tests de significativité, intervalles de confiance).
#include "compat.h"

#include <math.h>
#include <string.h>

#include "lyra.h"
#include "proba.h"
#include "widgets.h"
#include "work.h"

enum { T_PROP1, T_PROP2, T_MEAN1T, T_MEAN2T, T_MEAN1Z, T_CHI2, T_COUNT };

static const char *const TYPES[T_COUNT] = {
    "Une proportion", "Deux proportions", "Une moyenne (t)", "Deux moyennes (t)",
    "Une moyenne (z, \xcf\x83 connu)", "Ad" E_AIGU "quation (\xcf\x87\xc2\xb2)"};

// Données de chaque type : noms et valeurs par défaut
typedef struct {
  int n;
  const char *name[6];
  double def[6];
} fields_t;

static const fields_t FIELDS[T_COUNT] = {
    {2, {"Succ" E_GRAVE "s x", "Effectif n"}, {48, 100}},
    {4, {"Succ" E_GRAVE "s x1", "Effectif n1", "Succ" E_GRAVE "s x2", "Effectif n2"}, {48, 100, 60, 100}},
    {3, {"Moyenne", E_MAJ_AIGU "cart type s", "Effectif n"}, {10.4, 2, 30}},
    {6, {"Moyenne 1", E_MAJ_AIGU "cart type 1", "Effectif 1", "Moyenne 2", E_MAJ_AIGU "cart type 2", "Effectif 2"}, {10.4, 2, 30, 9.8, 2.5, 35}},
    {3, {"Moyenne", E_MAJ_AIGU "cart type \xcf\x83", "Effectif n"}, {10.4, 2, 30}},
    {0, {0}, {0}},
};

typedef struct {
  int screen;  // 0 : test ou intervalle, 1 : type, 2 : données, 3 : résultats
  bool interval;
  int msel, type, tsel, ttop, fsel, ftop, rsel, rtop;
  double f[T_COUNT][6];
  double h0[T_COUNT];  // valeur de l'hypothèse nulle
  int ha;              // 0 : ≠, 1 : <, 2 : >
  double alpha, conf;
  series_t obs;        // khi deux : observé, attendu
  int dc, dr, dfirst, dtop;
  bool init;
} inf_state_t;
#define IS ((inf_state_t *)g_app.c)

static const char *const HA[] = {"\xe2\x89\xa0", "<", ">"};

static void title(void) { status_bar("INF" E_MAJ_AIGU "RENCE"); }

/* ---------- calculs ---------- */

typedef struct {
  bool ok;
  const char *err;
  double est, se, stat, p, df, crit, lo, hi;
  int law;  // L_NORMAL, L_STUDENT ou L_CHI2
} res_t;

static double cdf0(int law, double x, double df) {
  if (law == L_NORMAL) return normal_cdf(x, 0, 1);
  if (law == L_STUDENT) return student_cdf(x, df);
  return chi2_cdf(x, df);
}

static res_t compute(void) {
  res_t r;
  memset(&r, 0, sizeof r);
  double *f = IS->f[IS->type];
  double h0 = IS->h0[IS->type];
  r.ok = true;
  r.law = L_NORMAL;
  switch (IS->type) {
    case T_PROP1: {
      double x = f[0], n = f[1];
      if (!(n > 0) || x < 0 || x > n) { r.err = "Il faut 0 \xe2\x89\xa4 x \xe2\x89\xa4 n et n > 0"; break; }
      r.est = x / n;
      if (IS->interval) r.se = sqrt(r.est * (1 - r.est) / n);
      else {
        if (!(h0 > 0 && h0 < 1)) { r.err = "p0 doit " E_GRAVE "tre entre 0 et 1"; break; }
        r.se = sqrt(h0 * (1 - h0) / n);
        r.stat = (r.est - h0) / r.se;
      }
      break;
    }
    case T_PROP2: {
      double x1 = f[0], n1 = f[1], x2 = f[2], n2 = f[3];
      if (!(n1 > 0 && n2 > 0) || x1 < 0 || x1 > n1 || x2 < 0 || x2 > n2) { r.err = "Il faut 0 \xe2\x89\xa4 x \xe2\x89\xa4 n et n > 0"; break; }
      double p1 = x1 / n1, p2 = x2 / n2;
      r.est = p1 - p2;
      if (IS->interval) r.se = sqrt(p1 * (1 - p1) / n1 + p2 * (1 - p2) / n2);
      else {
        double pp = (x1 + x2) / (n1 + n2);
        r.se = sqrt(pp * (1 - pp) * (1 / n1 + 1 / n2));
        r.stat = (r.est - h0) / r.se;
      }
      break;
    }
    case T_MEAN1T: case T_MEAN1Z: {
      double m = f[0], s = f[1], n = f[2];
      if (!(s > 0) || !(n >= 2)) { r.err = "Il faut un " E_AIGU "cart type > 0 et n \xe2\x89\xa5 2"; break; }
      r.est = m;
      r.se = s / sqrt(n);
      if (IS->type == T_MEAN1T) { r.law = L_STUDENT; r.df = n - 1; }
      r.stat = (m - h0) / r.se;
      break;
    }
    case T_MEAN2T: {
      double m1 = f[0], s1 = f[1], n1 = f[2], m2 = f[3], s2 = f[4], n2 = f[5];
      if (!(s1 > 0 && s2 > 0) || !(n1 >= 2 && n2 >= 2)) { r.err = "Il faut des " E_AIGU "carts types > 0 et n \xe2\x89\xa5 2"; break; }
      double v1 = s1 * s1 / n1, v2 = s2 * s2 / n2;
      r.est = m1 - m2;
      r.se = sqrt(v1 + v2);
      r.law = L_STUDENT;
      r.df = (v1 + v2) * (v1 + v2) / (v1 * v1 / (n1 - 1) + v2 * v2 / (n2 - 1));  // Welch
      r.stat = (r.est - h0) / r.se;
      break;
    }
    case T_CHI2: {
      double s = 0;
      int k = 0;
      for (int i = 0; i < IS->obs.n; i++) {
        if (!dt_row_ok(&IS->obs, i)) continue;
        double o = IS->obs.v[0][i], e = IS->obs.v[1][i];
        if (!(e > 0)) { r.err = "Les effectifs attendus doivent " E_GRAVE "tre > 0"; break; }
        s += (o - e) * (o - e) / e;
        k++;
      }
      if (!r.err && k < 2) r.err = "Il faut au moins deux lignes compl" E_GRAVE "tes";
      r.law = L_CHI2;
      r.df = k - 1;
      r.stat = s;
      break;
    }
  }
  if (r.err) { r.ok = false; return r; }
  if (r.se == 0 && IS->type != T_CHI2) { r.ok = false; r.err = "Erreur type nulle"; return r; }
  if (IS->interval) {
    double q = 1 - (1 - IS->conf) / 2;
    r.crit = r.law == L_STUDENT ? student_inv(q, r.df) : normal_inv(q, 0, 1);
    r.lo = r.est - r.crit * r.se;
    r.hi = r.est + r.crit * r.se;
  } else if (r.law == L_CHI2) {
    r.p = 1 - chi2_cdf(r.stat, r.df);
  } else {
    double c = cdf0(r.law, r.stat, r.df);
    r.p = IS->ha == 1 ? c : IS->ha == 2 ? 1 - c : 2 * (c < 0.5 ? c : 1 - c);
    if (r.p > 1) r.p = 1;
  }
  return r;
}

/* ---------- écrans ---------- */

static const char *h0_name(void) {
  switch (IS->type) {
    case T_PROP1: return "p0";
    case T_PROP2: return "p1 - p2";
    case T_MEAN2T: return "\xce\xbc""1 - \xce\xbc""2";
    default: return "\xce\xbc""0";
  }
}

static void mode_row(int i, char *label, char *value, void *ctx) {
  strcpy(label, i == 0 ? "Test de significativit" E_AIGU : "Intervalle de confiance");
}

static int ntypes(void) { return IS->interval ? T_COUNT - 1 : T_COUNT; }

static void type_row(int i, char *label, char *value, void *ctx) { strcpy(label, TYPES[i]); }

// Lignes des données : [hypothèses], champs, seuil ou niveau, « Calculer »
static int nfields(void) {
  if (IS->type == T_CHI2) return 3;  // tableau, α, calculer
  return (IS->interval ? 0 : 2) + FIELDS[IS->type].n + 2;
}

static void field_row(int i, char *label, char *value, void *ctx) {
  int nf = nfields();
  if (i == nf - 1) {
    strcpy(label, "Calculer");
    strcpy(value, ">");
    return;
  }
  if (i == nf - 2) {
    strcpy(label, IS->interval ? "Niveau de confiance" : "Seuil \xce\xb1");
    fmt_num(IS->interval ? IS->conf : IS->alpha, value, 8);
    return;
  }
  if (IS->type == T_CHI2) {
    strcpy(label, "Effectifs observ" E_AIGU "s et attendus");
    snprintf(value, 64, "%d lignes", IS->obs.n);
    return;
  }
  if (!IS->interval) {
    if (i == 0) {
      snprintf(label, 64, "H0 : %s =", h0_name());
      fmt_num(IS->h0[IS->type], value, 8);
      return;
    }
    if (i == 1) {
      strcpy(label, "Hypoth" E_GRAVE "se alternative");
      snprintf(value, 64, "%s %s ", h0_name(), HA[IS->ha]);
      fmt_num(IS->h0[IS->type], value + strlen(value), 8);
      return;
    }
    i -= 2;
  }
  strcpy(label, FIELDS[IS->type].name[i]);
  fmt_num(IS->f[IS->type][i], value, 10);
}

static void result_row(int i, char *label, char *value, void *ctx) {
  res_t *r = ctx;
  const char *sn = r->law == L_STUDENT ? "t" : r->law == L_CHI2 ? "\xcf\x87\xc2\xb2" : "z";
  bool has_df = r->law != L_NORMAL;
  if (IS->interval) {
    const char *names[] = {"Estimation", "Borne inf" E_AIGU "rieure", "Borne sup" E_AIGU "rieure", "Marge d'erreur", "Erreur type", "Valeur critique", "Degr" E_AIGU "s de libert" E_AIGU};
    double vals[] = {r->est, r->lo, r->hi, r->crit * r->se, r->se, r->crit, r->df};
    strcpy(label, names[i]);
    if (i == 5) snprintf(label, 64, "Valeur critique %s*", sn);
    fmt_num(vals[i], value, 10);
    return;
  }
  if (i == 0) {
    bool rej = r->p < IS->alpha;
    strcpy(label, rej ? "H0 rejet" E_AIGU "e" : "H0 non rejet" E_AIGU "e");
    snprintf(value, 64, rej ? "p < \xce\xb1" : "p \xe2\x89\xa5 \xce\xb1");
    return;
  }
  if (i == 1) { snprintf(label, 64, "Statistique %s", sn); fmt_num(r->stat, value, 10); return; }
  if (i == 2) { strcpy(label, "p-valeur"); fmt_num(r->p, value, 10); return; }
  if (has_df && i == 3) { strcpy(label, "Degr" E_AIGU "s de libert" E_AIGU); fmt_num(r->df, value, 10); return; }
  if (IS->type != T_CHI2) {
    strcpy(label, "Estimation");
    fmt_num(r->est, value, 10);
  }
}

static int nresults(const res_t *r) {
  if (IS->interval) return r->law == L_STUDENT ? 7 : 6;
  if (IS->type == T_CHI2) return 4;
  return r->law == L_STUDENT ? 5 : 4;
}

#define GY1 120

static double dist_pdf(void *ctx, double x) {
  res_t *r = ctx;
  if (r->law == L_NORMAL) return normal_pdf(x, 0, 1);
  if (r->law == L_STUDENT) return student_pdf(x, r->df);
  return chi2_pdf(x, r->df);
}

static void draw_test_graph(res_t *r) {
  plot_t pl;
  pl.y0 = SB_H;
  pl.y1 = GY1;
  double m = fabs(r->stat) + 1;
  if (r->law == L_CHI2) {
    double hi = r->df + 4 * sqrt(2 * r->df);
    if (r->stat * 1.2 > hi) hi = r->stat * 1.2;
    pl.xmin = -hi * 0.04;
    pl.xmax = hi;
  } else {
    pl.xmax = m > 4 ? m : 4;
    pl.xmin = -pl.xmax;
  }
  double top = 0;
  for (int i = 0; i < SCR_W; i += 2) {
    double y = dist_pdf(r, pl_xv(&pl, i));
    if (isfinite(y) && y > top) top = y;
  }
  if (r->law == L_CHI2 && r->df < 3 && top > 0.6) top = 0.6;
  pl.ymin = -top * 0.28;
  pl.ymax = top * 1.15;
  pl_frame(&pl, false);
  ui_clip(0, pl.y0, SCR_W, pl.y1 - pl.y0);
  int y0 = pl_y(&pl, 0), xs = pl_x(&pl, r->stat), xm = pl_x(&pl, -r->stat);
  for (int px = 0; px < SCR_W; px++) {
    bool in;
    if (r->law == L_CHI2 || IS->ha == 2) in = px >= xs;
    else if (IS->ha == 1) in = px <= xs;
    else in = r->stat >= 0 ? (px >= xs || px <= xm) : (px <= xs || px >= xm);
    if (!in) continue;
    double v = dist_pdf(r, pl_xv(&pl, px));
    if (!isfinite(v)) v = pl.ymax;
    int y = pl_y(&pl, v);
    if (y < y0) fill(px, y, 1, y0 - y, C_ACC_L);
  }
  pl_curve(&pl, dist_pdf, r, C_ACC_D);
  fill(xs, pl.y0, 1, pl.y1 - pl.y0, C_CORAL);
  ui_noclip();
}

static void draw_interval_graph(res_t *r) {
  fill(0, SB_H, SCR_W, GY1 - SB_H, C_WHITE);
  plot_t pl;
  pl.y0 = SB_H;
  pl.y1 = GY1;
  double w = r->hi - r->lo;
  pl.xmin = r->lo - w * 0.3;
  pl.xmax = r->hi + w * 0.3;
  pl.ymin = -1;
  pl.ymax = 1;
  int y = (SB_H + GY1) / 2;
  fill(10, y, SCR_W - 20, 1, C_AXIS);
  int a = pl_x(&pl, r->lo), b = pl_x(&pl, r->hi), c = pl_x(&pl, r->est);
  fill(a, y - 5, b - a + 1, 11, C_ACC);
  fill(a, y - 10, 2, 21, C_ACC_D);
  fill(b - 1, y - 10, 2, 21, C_ACC_D);
  pl_dot(c, y, 4, C_CORAL);
  char s[32];
  fmt_num(r->lo, s, 6);
  text_center(s, a, y + 14, false, C_INK, C_WHITE);
  fmt_num(r->hi, s, 6);
  text_center(s, b, y + 14, false, C_INK, C_WHITE);
  fmt_num(r->est, s, 6);
  text_center(s, c, y - 28, false, C_CORAL, C_WHITE);
}

static void draw_obs(void);

static void redraw(void) {
  title();
  content_clear(SB_H);
  if (IS->screen == 0) {
    text("Choisir le type de calcul", 12, SB_H + 4, false, C_MUTED, C_BG2);
    int top = 0;
    list_draw(SB_H + 22, SCR_H - 4, 2, IS->msel, &top, mode_row, 0, true);
  } else if (IS->screen == 1) {
    text(IS->interval ? "Intervalle de confiance" : "Test de significativit" E_AIGU, 12, SB_H + 4, false, C_MUTED, C_BG2);
    list_draw(SB_H + 22, SCR_H - 4, ntypes(), IS->tsel, &IS->ttop, type_row, 0, true);
  } else if (IS->screen == 2) {
    text(TYPES[IS->type], 12, SB_H + 4, false, C_MUTED, C_BG2);
    list_draw(SB_H + 22, SCR_H - 22, nfields(), IS->fsel, &IS->ftop, field_row, 0, false);
    hint("OK : modifier", C_BG2);
  } else if (IS->screen == 3) {
    res_t r = compute();
    if (IS->interval) draw_interval_graph(&r);
    else draw_test_graph(&r);
    fill(0, GY1, SCR_W, 1, C_LINE);
    list_draw(GY1 + 4, SCR_H - 2, nresults(&r), IS->rsel, &IS->rtop, result_row, &r, false);
  } else {
    draw_obs();
  }
}

/* ---------- tableau du khi deux ---------- */

static const char *const OBS_NAMES[] = {"Observ" E_AIGU, "Attendu"};
static const color_t OBS_COLORS[] = {C_INK};

static dtable_t obs_table(void) {
  dtable_t t = {&IS->obs, 1, OBS_NAMES, OBS_COLORS, NAN, &IS->dc, &IS->dr, &IS->dfirst, &IS->dtop};
  return t;
}

static void draw_obs(void) {
  dtable_t t = obs_table();
  dt_draw(&t, SB_H, true);
}

static void edit_field(void) {
  int i = IS->fsel, nf = nfields();
  if (i == nf - 1) {
    res_t r = compute();
    if (!r.ok) { message(r.err); return; }
    IS->screen = 3;
    IS->rsel = -1;
    IS->rtop = 0;
    return;
  }
  if (i == nf - 2) {
    double *v = IS->interval ? &IS->conf : &IS->alpha;
    double old = *v;
    if (input_number(IS->interval ? "Niveau de confiance" : "Seuil", IS->interval ? "niveau=" : "\xce\xb1=", v) && !(*v > 0 && *v < 1)) {
      *v = old;
      message("Valeur entre 0 et 1");
    }
    return;
  }
  if (IS->type == T_CHI2) {
    IS->screen = 4;
    return;
  }
  if (!IS->interval) {
    if (i == 0) {
      char lab[24];
      snprintf(lab, sizeof lab, "%s=", h0_name());
      input_number("Hypoth" E_GRAVE "se nulle", lab, &IS->h0[IS->type]);
      return;
    }
    if (i == 1) {
      char it[3][24];
      const char *items[3];
      for (int k = 0; k < 3; k++) {
        snprintf(it[k], sizeof it[k], "%s %s", h0_name(), HA[k]);
        items[k] = it[k];
      }
      int k = menu("Hypoth" E_GRAVE "se alternative", items, 3, IS->ha);
      if (k >= 0) IS->ha = k;
      return;
    }
    i -= 2;
  }
  char lab[32];
  snprintf(lab, sizeof lab, "%s=", FIELDS[IS->type].name[i]);
  input_number("Donn" E_AIGU "e", lab, &IS->f[IS->type][i]);
}

void app_inference(void) {
  if (!app_load("inference", sizeof(inf_state_t)) || !IS->init) {
    memset(IS, 0, sizeof *IS);
    IS->init = true;
    for (int t = 0; t < T_COUNT; t++)
      for (int k = 0; k < 6; k++) IS->f[t][k] = FIELDS[t].def[k];
    IS->h0[T_PROP1] = 0.5;
    IS->h0[T_MEAN1T] = IS->h0[T_MEAN1Z] = 10;
    IS->alpha = 0.05;
    IS->conf = 0.95;
    double o[] = {48, 35, 17}, e[] = {50, 30, 20};
    for (int k = 0; k < 3; k++) {
      IS->obs.v[0][k] = o[k];
      IS->obs.v[1][k] = e[k];
    }
    IS->obs.n = 3;
  }
  redraw();
  for (;;) {
    ev_t e = next_event(-1);
    switch (IS->screen) {
      case 0:
        if (list_nav(e, 2, &IS->msel)) break;
        if (e == K_BACK) return;
        if (e == K_OK || e == K_EXE || e == K_RIGHT) {
          IS->interval = IS->msel == 1;
          if (IS->tsel >= ntypes()) IS->tsel = 0;
          IS->screen = 1;
        }
        break;
      case 1:
        if (list_nav(e, ntypes(), &IS->tsel)) break;
        if (e == K_BACK || e == K_LEFT) IS->screen = 0;
        if (e == K_OK || e == K_EXE || e == K_RIGHT) {
          IS->type = IS->tsel;
          IS->fsel = 0;
          IS->ftop = 0;
          IS->screen = 2;
        }
        break;
      case 2:
        if (list_nav(e, nfields(), &IS->fsel)) break;
        if (e == K_BACK || e == K_LEFT) IS->screen = 1;
        if (e == K_OK || e == K_EXE || e == K_RIGHT) edit_field();
        break;
      case 3: {
        res_t r = compute();
        if (e == K_DOWN || e == K_UP) {
          if (IS->rsel < 0) IS->rsel = 0;
          else list_nav(e, nresults(&r), &IS->rsel);
        }
        if (e == K_BACK || e == K_LEFT || e == K_OK || e == K_EXE) IS->screen = 2;
        break;
      }
      default: {
        dtable_t t = obs_table();
        int k = dt_key(&t, e, SB_H, redraw);
        if (k == DT_UP || (k == DT_IGNORED && e == K_BACK)) IS->screen = 2;
        break;
      }
    }
    redraw();
  }
}
