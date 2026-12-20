// Lyra : application Statistiques (séries, histogramme, boîte à moustaches, indicateurs).
#include "compat.h"

#include <math.h>
#include <string.h>

#include "lyra.h"
#include "widgets.h"
#include "work.h"

#define NS 3

typedef struct {
  series_t s[NS];
  int tab;
  bool on_tabs;
  int dc, dr, dfirst, dtop;
  int hser, hbar;
  bool hset;
  double hstart, hwidth;
  int bser, bval;
  int ssel, stop;
} stat_state_t;
#define SS ((stat_state_t *)g_app.c)

static const char *const TABS[] = {"Donn" E_AIGU "es", "Histogramme", "Bo" "\xc3\xae" "te", "Stats"};
static const char *const NAMES[] = {"V1", "N1", "V2", "N2", "V3", "N3"};
static const char *const SNAMES[] = {"V1/N1", "V2/N2", "V3/N3"};
static const color_t COLORS[NS] = {C_CORAL, C_INDIGO, RGB(0x0d, 0x9c, 0x8c)};

/* ---------- indicateurs ---------- */

typedef struct {
  bool ok;
  int k;  // valeurs distinctes retenues
  double n, sum, sum2, mean, var, sd, sd1, min, max, q1, med, q3;
} desc_t;

static desc_t describe(const series_t *s) {
  desc_t d;
  memset(&d, 0, sizeof d);
  double x[DT_MAX], w[DT_MAX];
  int k = 0;
  for (int i = 0; i < s->n; i++) {
    if (!dt_row_ok(s, i) || s->v[1][i] < 0) continue;
    if (s->v[1][i] == 0) continue;
    x[k] = s->v[0][i];
    w[k] = s->v[1][i];
    // tri par insertion
    int j = k - 1;
    while (j >= 0 && x[j] > x[k]) j--;
    double xv = x[k], wv = w[k];
    for (int m = k; m > j + 1; m--) { x[m] = x[m - 1]; w[m] = w[m - 1]; }
    x[j + 1] = xv;
    w[j + 1] = wv;
    k++;
  }
  if (k == 0) return d;
  d.ok = true;
  d.k = k;
  for (int i = 0; i < k; i++) {
    d.n += w[i];
    d.sum += w[i] * x[i];
    d.sum2 += w[i] * x[i] * x[i];
  }
  d.mean = d.sum / d.n;
  double ss = 0;
  for (int i = 0; i < k; i++) ss += w[i] * (x[i] - d.mean) * (x[i] - d.mean);
  d.var = ss / d.n;
  d.sd = sqrt(d.var);
  d.sd1 = d.n > 1 ? sqrt(ss / (d.n - 1)) : NAN;
  d.min = x[0];
  d.max = x[k - 1];
  // quartiles : plus petite valeur dont l'effectif cumulé atteint le quart (trois quarts)
  double cum = 0, eps = 1e-9 * d.n;
  bool q1 = false, me = false, q3 = false;
  for (int i = 0; i < k; i++) {
    cum += w[i];
    if (!q1 && cum >= d.n / 4 - eps) { d.q1 = x[i]; q1 = true; }
    if (!me && cum >= d.n / 2 - eps) {
      d.med = (fabs(cum - d.n / 2) <= eps && i + 1 < k) ? (x[i] + x[i + 1]) / 2 : x[i];
      me = true;
    }
    if (!q3 && cum >= 3 * d.n / 4 - eps) { d.q3 = x[i]; q3 = true; }
  }
  return d;
}

static void title(void) { status_bar("STATISTIQUES"); }

static dtable_t table(void) {
  dtable_t t = {SS->s, NS, NAMES, COLORS, 1, &SS->dc, &SS->dr, &SS->dfirst, &SS->dtop};
  return t;
}

static int first_nonempty(int from, int dir) {
  for (int k = 0; k < NS; k++) {
    int i = ((from + dir * k) % NS + NS) % NS;
    if (describe(&SS->s[i]).ok) return i;
  }
  return -1;
}

static void empty_note(void) {
  fill(0, CY, SCR_W, SCR_H - CY, C_WHITE);
  text_center("Aucune donn" E_AIGU "e", SCR_W / 2, CY + 80, true, C_MUTED, C_WHITE);
  text_center("Saisissez des valeurs dans l'onglet Donn" E_AIGU "es", SCR_W / 2, CY + 104, false, C_MUTED, C_WHITE);
}

/* ---------- histogramme ---------- */

static void classes(const desc_t *d, double *start, double *width, int *nb) {
  if (SS->hset) {
    *start = SS->hstart;
    *width = SS->hwidth;
  } else {
    *width = pl_step(d->max - d->min, 6);
    if (!(*width > 0)) *width = 1;
    *start = floor(d->min / *width) * *width;
  }
  int n = (int)floor((d->max - *start) / *width) + 1;
  if (n < 1) n = 1;
  if (n > 60) n = 60;
  *nb = n;
}

static double bar_count(const series_t *s, double a, double b) {
  double c = 0;
  for (int i = 0; i < s->n; i++)
    if (dt_row_ok(s, i) && s->v[0][i] >= a && s->v[0][i] < b && s->v[1][i] > 0) c += s->v[1][i];
  return c;
}

static void draw_hist(void) {
  int si = SS->hser;
  if (si < 0 || si >= NS || !describe(&SS->s[si]).ok) si = SS->hser = first_nonempty(0, 1);
  if (si < 0) { empty_note(); return; }
  desc_t d = describe(&SS->s[si]);
  double start, width;
  int nb;
  classes(&d, &start, &width, &nb);
  if (SS->hbar >= nb) SS->hbar = nb - 1;
  if (SS->hbar < 0) SS->hbar = 0;
  double top = 0;
  for (int k = 0; k < nb; k++) {
    double c = bar_count(&SS->s[si], start + k * width, start + (k + 1) * width);
    if (c > top) top = c;
  }
  plot_t pl = {start - width * 0.6, start + (nb + 0.6) * width, -top * 0.18, top * 1.15, CY, SCR_H - 20};
  if (!(top > 0)) { pl.ymin = -0.2; pl.ymax = 1; }
  pl_frame(&pl, false);
  ui_clip(0, pl.y0, SCR_W, pl.y1 - pl.y0);
  int y0 = pl_y(&pl, 0);
  for (int k = 0; k < nb; k++) {
    double a = start + k * width, c = bar_count(&SS->s[si], a, a + width);
    int x0 = pl_x(&pl, a), x1 = pl_x(&pl, a + width), y = pl_y(&pl, c);
    if (c > 0) fill(x0 + 1, y, x1 - x0 - 1, y0 - y, k == SS->hbar && !SS->on_tabs ? C_ACC : COLORS[si]);
  }
  ui_noclip();
  text(SNAMES[si], 6, CY + 3, false, COLORS[si], C_WHITE);
  char a[24], b[24], l[64], r[64], cs[24], fs[24];
  double x = start + SS->hbar * width, c = bar_count(&SS->s[si], x, x + width);
  fmt_num(x, a, 6);
  fmt_num(x + width, b, 6);
  fmt_num(c, cs, 6);
  fmt_num(c / d.n, fs, 4);
  snprintf(l, sizeof l, "[%s ; %s[", a, b);
  snprintf(r, sizeof r, "effectif %s  fr" E_AIGU "q. %s", cs, fs);
  pl_banner(SCR_H - 20, l, r, C_INK);
}

static void hist_menu(void) {
  static const char *const items[] = {"D" E_AIGU "but des classes", "Largeur des classes", "R" E_AIGU "glage automatique"};
  int k = menu("Histogramme", items, 3, 0);
  int si = SS->hser;
  if (si < 0 || si >= NS || !describe(&SS->s[si]).ok) return;
  desc_t d = describe(&SS->s[si]);
  double start, width;
  int nb;
  classes(&d, &start, &width, &nb);
  if (k == 0 && input_number("D" E_AIGU "but", "d" E_AIGU "but=", &start)) {
    SS->hset = true;
    SS->hstart = start;
    SS->hwidth = width;
  }
  if (k == 1) {
    double w = width;
    if (input_number("Largeur", "largeur=", &w)) {
      if (w > 0) {
        SS->hset = true;
        SS->hstart = start;
        SS->hwidth = w;
      } else message("Largeur positive attendue");
    }
  }
  if (k == 2) SS->hset = false;
}

/* ---------- boîte à moustaches ---------- */

static double box_value(const desc_t *d, int i) {
  double v[5] = {d->min, d->q1, d->med, d->q3, d->max};
  return v[i];
}

static void draw_box(void) {
  if (first_nonempty(0, 1) < 0) { empty_note(); return; }
  if (SS->bser < 0 || SS->bser >= NS || !describe(&SS->s[SS->bser]).ok) SS->bser = first_nonempty(0, 1);
  double lo = INFINITY, hi = -INFINITY;
  int shown[NS], ns = 0;
  for (int i = 0; i < NS; i++) {
    desc_t d = describe(&SS->s[i]);
    if (!d.ok) continue;
    shown[ns++] = i;
    if (d.min < lo) lo = d.min;
    if (d.max > hi) hi = d.max;
  }
  plot_t pl = {0, 1, 0, 1, CY, SCR_H - 20};
  pl_fit(lo, hi, 0.08, &pl.xmin, &pl.xmax);
  fill(0, CY, SCR_W, pl.y1 - CY, C_WHITE);
  // axe gradué en bas
  int ya = pl.y1 - 22;
  fill(0, ya, SCR_W, 1, C_AXIS);
  double st = pl_step(pl.xmax - pl.xmin, 7);
  char b[32];
  int last = -100;
  for (double g = ceil(pl.xmin / st) * st; g <= pl.xmax; g += st) {
    int x = pl_x(&pl, g);
    fill(x, ya - 2, 1, 5, C_AXIS);
    fmt_num(fabs(g) < st * 1e-9 ? 0 : g, b, 5);
    int w = text_w(b, false);
    if (x - w / 2 < last + 6 || x - w / 2 < 2 || x + w / 2 > SCR_W - 2) continue;
    text(b, x - w / 2, ya + 4, false, C_MUTED, C_WHITE);
    last = x + w / 2;
  }
  int band = (ya - CY - 6) / (ns > 0 ? ns : 1);
  for (int k = 0; k < ns; k++) {
    int i = shown[k];
    desc_t d = describe(&SS->s[i]);
    int cy = CY + 6 + band * k + band / 2, h = band > 40 ? 24 : band / 2;
    color_t c = COLORS[i];
    int xmn = pl_x(&pl, d.min), xq1 = pl_x(&pl, d.q1), xme = pl_x(&pl, d.med), xq3 = pl_x(&pl, d.q3), xmx = pl_x(&pl, d.max);
    fill(xmn, cy, xq1 - xmn, 1, c);
    fill(xq3, cy, xmx - xq3, 1, c);
    fill(xmn, cy - h / 4, 1, h / 2, c);
    fill(xmx, cy - h / 4, 1, h / 2, c);
    fill(xq1, cy - h / 2, xq3 - xq1 + 1, h, c);
    fill(xq1 + 1, cy - h / 2 + 1, xq3 - xq1 - 1, h - 2, C_WHITE);
    fill(xme, cy - h / 2, 2, h, c);
    if (i == SS->bser && !SS->on_tabs) {
      int xs = pl_x(&pl, box_value(&d, SS->bval));
      fill_round(xs - 4, cy - h / 2 - 9, 9, 7, 2, C_ACC_D);
      fill(xs, cy - h / 2 - 2, 1, h + 4, C_ACC_D);
    }
  }
  desc_t d = describe(&SS->s[SS->bser]);
  static const char *const VN[] = {"Minimum", "Premier quartile", "M" E_AIGU "diane", "Troisi" E_GRAVE "me quartile", "Maximum"};
  char l[64], v[24];
  fmt_num(box_value(&d, SS->bval), v, 7);
  snprintf(l, sizeof l, "%s : %s", VN[SS->bval], v);
  pl_banner(SCR_H - 20, l, SNAMES[SS->bser], C_INK);
}

/* ---------- indicateurs ---------- */

#define NSTAT 14
static const char *const SLAB[NSTAT] = {
    "Effectif total", "Minimum", "Premier quartile Q1", "M" E_AIGU "diane", "Troisi" E_GRAVE "me quartile Q3",
    "Maximum", E_MAJ_AIGU "tendue", E_MAJ_AIGU "cart interquartile", "Moyenne", E_MAJ_AIGU "cart type \xcf\x83",
    E_MAJ_AIGU "cart type s", "Variance", "Somme", "Somme des carr" E_AIGU "s"};

typedef struct {
  int ns, idx[NS];
  desc_t d[NS];
} stat_ctx_t;

static void stat_cell(int row, int col, char *label, char *value, void *vctx) {
  stat_ctx_t *c = vctx;
  if (col < 0) { strcpy(label, SLAB[row]); return; }
  desc_t *d = &c->d[col];
  double v[NSTAT] = {d->n, d->min, d->q1, d->med, d->q3, d->max, d->max - d->min, d->q3 - d->q1,
                     d->mean, d->sd, d->sd1, d->var, d->sum, d->sum2};
  if (c->ns == 1) fmt_num(v[row], value, 10);
  else fmt_fit(v[row], value, 60);
}

static void draw_stats(void) {
  stat_ctx_t c;
  c.ns = 0;
  const char *heads[NS];
  color_t cols[NS];
  for (int i = 0; i < NS; i++) {
    desc_t d = describe(&SS->s[i]);
    if (!d.ok) continue;
    c.idx[c.ns] = i;
    c.d[c.ns] = d;
    heads[c.ns] = SNAMES[i];
    cols[c.ns] = COLORS[i];
    c.ns++;
  }
  if (!c.ns) { empty_note(); return; }
  vtable_draw(CY, SCR_H, NSTAT, c.ns, SS->on_tabs ? -1 : SS->ssel, &SS->stop, heads, cols, stat_cell, &c);
}

/* ---------- application ---------- */

static void redraw(void) {
  title();
  tabs(TABS, 4, SS->tab, SS->on_tabs);
  if (SS->tab == 0) {
    dtable_t t = table();
    dt_draw(&t, CY, !SS->on_tabs);
  } else if (SS->tab == 1) draw_hist();
  else if (SS->tab == 2) draw_box();
  else draw_stats();
}

void app_stats(void) {
  if (!app_load("stats", sizeof(stat_state_t))) SS->hser = 0;
  redraw();
  for (;;) {
    ev_t e = next_event(-1);
    if (e == K_SHIFT || e == K_ALPHA || e == K_ALPHA_LOCK) { title(); continue; }
    if (SS->on_tabs) {
      if (e == K_LEFT && SS->tab > 0) SS->tab--;
      else if (e == K_RIGHT && SS->tab < 3) SS->tab++;
      else if (e == K_DOWN || e == K_OK || e == K_EXE) SS->on_tabs = false;
      else if (e == K_BACK) return;
      redraw();
      continue;
    }
    if (SS->tab == 0) {
      dtable_t t = table();
      int k = dt_key(&t, e, CY, redraw);
      if (k == DT_UP || (k == DT_IGNORED && e == K_BACK)) SS->on_tabs = true;
    } else if (SS->tab == 1) {
      if (e == K_LEFT) SS->hbar--;
      else if (e == K_RIGHT) SS->hbar++;
      else if (e == K_UP) SS->on_tabs = true;
      else if (e == K_DOWN) { int n = first_nonempty(SS->hser + 1, 1); if (n >= 0) SS->hser = n; }
      else if (e == K_OK || e == K_EXE || e == K_TOOLBOX) hist_menu();
      else if (e == K_BACK) SS->on_tabs = true;
    } else if (SS->tab == 2) {
      if (e == K_LEFT && SS->bval > 0) SS->bval--;
      else if (e == K_RIGHT && SS->bval < 4) SS->bval++;
      else if (e == K_DOWN) {
        for (int i = SS->bser + 1; i < NS; i++)
          if (describe(&SS->s[i]).ok) { SS->bser = i; break; }
      } else if (e == K_UP) {
        int i = SS->bser - 1;
        while (i >= 0 && !describe(&SS->s[i]).ok) i--;
        if (i >= 0) SS->bser = i;
        else SS->on_tabs = true;
      } else if (e == K_BACK) SS->on_tabs = true;
    } else {
      if (!list_nav(e, NSTAT, &SS->ssel)) {
        if (e == K_UP || e == K_BACK) SS->on_tabs = true;
      }
    }
    redraw();
  }
}
