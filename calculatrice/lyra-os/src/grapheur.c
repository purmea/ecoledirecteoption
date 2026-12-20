// Lyra pour NumWorks : application Grapheur (expressions, courbes, tableau de valeurs).
#include "compat.h"
#include "work.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "editor.h"
#include "layout.h"
#include "lyra.h"

#define FMAX 4
#define TAB_H 20
#define CY (SB_H + TAB_H)       // haut du contenu
#define BANNER_H 20
#define GY0 CY
#define GY1 (SCR_H - BANNER_H)  // bas de la zone de tracé
#define GH (GY1 - GY0)

// État gardé quand on quitte l'application (dans g_app) ; les arbres des
// expressions sont refaits à l'ouverture dans la zone libre qui suit.
typedef struct {
  char fs[FMAX][ED_MAX + 1];
  int fn;
  double xmin, xmax, ymin, ymax, cx, tstart, tstep;
  bool need_auto, on_tabs;
  int cf, tab, lsel, trow;
} graph_state_t;
#define GS ((graph_state_t *)g_app.c)
#define FS (GS->fs)
#define fn (GS->fn)
#define FA_SIZE 2048
#define FA(i) (APP_FREE(sizeof(graph_state_t)) + (i) * FA_SIZE)
static node_t *FN[FMAX];
static const char FNAME[FMAX] = {'f', 'g', 'h', 'p'};
static const color_t FCOL[FMAX] = {C_CORAL, C_INDIGO, RGB(0x0d, 0x9c, 0x8c), RGB(0xd9, 0x93, 0x0f)};

#define xmin (GS->xmin)
#define xmax (GS->xmax)
#define ymin (GS->ymin)
#define ymax (GS->ymax)
#define need_auto (GS->need_auto)
#define cx (GS->cx)
#define cf (GS->cf)
static const char *note = NULL;

#define tab (GS->tab)
#define on_tabs (GS->on_tabs)
#define lsel (GS->lsel)  // ligne choisie dans la liste des expressions
#define tstart (GS->tstart)
#define tstep (GS->tstep)
#define trow (GS->trow)

static const char *const TABS[] = {"Expressions", "Graphique", "Tableau"};

static void compile(int i) {
  arena_t ar = {FA(i), FA_SIZE, 0};
  FN[i] = parse(FS[i], &ar);
}

static double fval(int i, double x) {
  if (!FN[i]) return NAN;
  return eval_d(FN[i], x, 0, g_settings.angle);
}

static double nice_step(double range, double target) {
  double raw = range / target, mag = pow(10, floor(log10(raw))), r = raw / mag;
  return (r < 1.5 ? 1 : r < 3 ? 2 : r < 7 ? 5 : 10) * mag;
}

static int px(double x) { return (int)lround((x - xmin) / (xmax - xmin) * (SCR_W - 1)); }
static int py(double y) {
  double v = GY0 + (ymax - y) / (ymax - ymin) * (GH - 1);
  if (v < -10000) v = -10000;
  if (v > 10000) v = 10000;
  return (int)lround(v);
}

static void auto_zoom(void) {
  double *vals = g_work.d;  // SCR_W valeurs
  double lo = INFINITY, hi = -INFINITY;
  for (int i = 0; i < fn; i++) {
    int n = 0;
    for (int c = 0; c < SCR_W; c += 2) {
      double y = fval(i, xmin + c * (xmax - xmin) / (SCR_W - 1));
      if (isfinite(y)) vals[n++] = y;
    }
    if (!n) continue;
    // tri par insertion puis quantiles 5 % / 95 % (ignore les asymptotes)
    for (int a = 1; a < n; a++) {
      double v = vals[a];
      int b = a - 1;
      while (b >= 0 && vals[b] > v) { vals[b + 1] = vals[b]; b--; }
      vals[b + 1] = v;
    }
    double q0 = vals[n / 20], q1 = vals[n - 1 - n / 20];
    if (q0 < lo) lo = q0;
    if (q1 > hi) hi = q1;
  }
  if (!isfinite(lo) || !isfinite(hi)) { ymin = -6; ymax = 6; return; }
  if (hi - lo < 1e-9) { lo -= 1; hi += 1; }
  double m = (hi - lo) * 0.15;
  ymin = lo - m;
  ymax = hi + m;
}


// Repère orthonormé centré verticalement sur le point du curseur
static void ortho(void) {
  double c = (ymin + ymax) / 2, unit = (xmax - xmin) / (SCR_W - 1);
  if (fn > 0) {
    double y = fval(cf, cx);
    if (isfinite(y)) c = y;
  }
  ymin = c - unit * (GH - 1) / 2;
  ymax = c + unit * (GH - 1) / 2;
}

/* ---------- liste des expressions ---------- */


static int list_top = 0;  // première ligne visible de la liste

// Mise en page 2D d'une fonction ; *small = petite police si trop haute.
static dnode_t *row_layout(int i, arena_t *ar, bool *small, bool *ok) {
  node_t *n = parse(FS[i], ar);
  dnode_t *d = n ? lay_expr(n, ar) : lay_text(FS[i], ar);
  *ok = n != NULL;
  lay_measure(d, false);
  *small = d->h > 26;
  if (*small) lay_measure(d, true);
  return d;
}

static void draw_list(void) {
  ui_clip(0, CY, SCR_W, SCR_H - CY);
  fill(0, CY, SCR_W, SCR_H - CY, C_BG2);
  int rows = fn < FMAX ? fn + 1 : fn;
  int rh[FMAX + 1];
  for (int i = 0; i < rows; i++) {
    rh[i] = 32;
    if (i < fn) {
      arena_t ar = {g_work.c, WORK_SIZE, 0};
      bool small, ok;
      dnode_t *d = row_layout(i, &ar, &small, &ok);
      if (d->h + 10 > rh[i]) rh[i] = d->h + 10;
    }
  }
  // défilement : la ligne choisie reste visible
  int top = CY + 6, bottom = SCR_H - 24;
  if (lsel < list_top) list_top = lsel;
  for (;;) {
    int h = 0;
    for (int k = list_top; k <= lsel && k < rows; k++) h += rh[k];
    if (h <= bottom - top || list_top >= lsel) break;
    list_top++;
  }
  int total = 0;
  for (int i = list_top; i < rows; i++) total += rh[i];
  if (total > bottom - top) total = bottom - top;
  fill_round(6, top - 1, SCR_W - 12, total + 2, 6, C_LINE);
  ui_clip(0, top, SCR_W, bottom - top + 1);
  int y = top;
  for (int i = list_top; i < rows && y < bottom; y += rh[i], i++) {
    bool s = !on_tabs && lsel == i;
    color_t bg = s ? C_ACC_L : C_WHITE;
    fill(7, y, SCR_W - 14, rh[i] - 1, bg);
    if (s) fill(7, y, 3, rh[i] - 1, C_ACC);
    if (i == fn) {
      text("+ Ajouter une fonction", 16, y + 8, false, C_MUTED, bg);
      continue;
    }
    int cy = y + (rh[i] - 1) / 2;
    fill_round(14, cy - 4, 8, 8, 3, FCOL[i]);
    char name[8];
    snprintf(name, sizeof name, "%c(x)=", FNAME[i]);
    text(name, 28, cy - 9, true, FCOL[i], bg);
    arena_t ar = {g_work.c, WORK_SIZE, 0};
    bool small, ok;
    dnode_t *d = row_layout(i, &ar, &small, &ok);
    ui_clip(80, y, SCR_W - 90, rh[i] - 1);
    lay_draw(d, 80, y + (rh[i] - 1 - d->h) / 2, small, ok ? C_INK : C_CORAL, bg);
    ui_clip(0, top, SCR_W, bottom - top + 1);
  }
  ui_clip(0, CY, SCR_W, SCR_H - CY);
  text("OK : modifier   effacer : supprimer", 10, SCR_H - 18, false, C_MUTED, C_BG2);
  ui_noclip();
}

static bool edit_function(int i) {
  editor_t ed;
  ed_set(&ed, i < fn ? FS[i] : "");
  char prefix[8];
  snprintf(prefix, sizeof prefix, "%c(x)=", FNAME[i]);
  bool on = true;
  for (;;) {
    fill(0, SCR_H - 34, SCR_W, 34, C_ACC_LL);
    fill(0, SCR_H - 34, SCR_W, 1, C_ACC);
    ed_draw(&ed, 6, SCR_H - 26, SCR_W - 12, prefix, on, C_ACC_LL);
    ev_t ev = next_event(500);
    if (ev == EV_NONE) { on = !on; continue; }
    on = true;
    if (ev == K_BACK) return false;
    if (ev == K_EXE || ev == K_OK) {
      if (ed.len == 0) return false;
      arena_t ar = {g_work.c, WORK_SIZE, 0};
      if (!parse(ed.buf, &ar)) {
        toast("Erreur de syntaxe");
        continue;
      }
      strcpy(FS[i], ed.buf);
      if (i == fn) fn++;
      compile(i);
      need_auto = true;
      return true;
    }
    if (ev == K_TOOLBOX) {
      static const char *const items[] = {"abs(x)", "root(x,n)", "floor(x)", "ceil(x)", "round(x,n)", "sinh(x)", "cosh(x)", "tanh(x)", "e"};
      static const char *const ins[] = {"abs(", "root(", "floor(", "ceil(", "round(", "sinh(", "cosh(", "tanh(", "e"};
      int c = menu("Outils", items, 9, 0);
      if (c >= 0) ed_insert(&ed, ins[c]);
      draw_list();
      continue;
    }
    ed_key(&ed, ev);
  }
}

static void delete_function(int i) {
  for (int k = i; k < fn - 1; k++) {
    strcpy(FS[k], FS[k + 1]);
    compile(k);
  }
  fn--;
  if (cf >= fn) cf = fn > 0 ? fn - 1 : 0;
  need_auto = true;
}

/* ---------- graphique ---------- */

static void label_num(double v, char *b) {
  fmt_double(fabs(v) < 1e-12 ? 0 : v, b, 4);
}

static void draw_banner(void) {
  fill(0, GY1, SCR_W, BANNER_H, C_ACC_LL);
  fill(0, GY1, SCR_W, 1, C_LINE);
  if (fn == 0) {
    text("Aucune fonction a" "\xcc\x80" " tracer", 8, GY1 + 3, false, C_MUTED, C_ACC_LL);
    return;
  }
  char b[64], v[32];
  fmt_double(fabs(cx) < (xmax - xmin) * 1e-9 ? 0 : cx, v, 7);
  snprintf(b, sizeof b, "x=%s", v);
  text(b, 6, GY1 + 3, false, C_INK, C_ACC_LL);
  int xend = 6 + text_w(b, false) + 2 * FONT_SW;
  double y = fval(cf, cx);
  if (isfinite(y)) fmt_double(fabs(y) < 1e-12 ? 0 : y, v, 7);
  else strcpy(v, "non d" E_AIGU "fini");
  snprintf(b, sizeof b, "%c(x)=%s", FNAME[cf], v);
  int x2 = 6 + (text_len("x=") + 9) * FONT_SW;
  if (xend > x2) x2 = xend;
  text(b, x2, GY1 + 3, false, FCOL[cf], C_ACC_LL);
  if (note) text_right(note, SCR_W - 6, GY1 + 3, false, C_ACC_D, C_ACC_LL);
}

static void draw_graph(void) {
  ui_clip(0, GY0, SCR_W, GH);
  fill(0, GY0, SCR_W, GH, C_WHITE);
  double xs = nice_step(xmax - xmin, 8), ys = nice_step(ymax - ymin, 6);
  for (double g = ceil(xmin / xs) * xs; g <= xmax; g += xs) fill(px(g), GY0, 1, GH, C_GRID);
  for (double g = ceil(ymin / ys) * ys; g <= ymax; g += ys) fill(0, py(g), SCR_W, 1, C_GRID);
  int ax = px(0), ay = py(0);
  bool xin = ymin < 0 && ymax > 0, yin = xmin < 0 && xmax > 0;
  if (xin) fill(0, ay, SCR_W, 1, C_AXIS);
  if (yin) fill(ax, GY0, 1, GH, C_AXIS);
  // Graduations
  char b[24];
  int ly = xin ? ay + 3 : GY1 - 16;
  if (ly > GY1 - 16) ly = ay - 16;
  int last = -100;
  for (double g = ceil(xmin / xs) * xs; g <= xmax; g += xs) {
    if (fabs(g) < xs / 2) continue;
    label_num(g, b);
    int w = text_w(b, false), x = px(g) - w / 2;
    if (x < 2 || x + w > SCR_W - 2 || x < last + 6) continue;
    text(b, x, ly, false, C_MUTED, C_WHITE);
    last = x + w;
  }
  int lx = yin ? ax + 4 : 4;
  for (double g = ceil(ymin / ys) * ys; g <= ymax; g += ys) {
    if (fabs(g) < ys / 2) continue;
    label_num(g, b);
    int y = py(g) - 7;
    if (y < GY0 + 1 || y + 14 > GY1 - 1) continue;
    int x = lx;
    if (x + text_w(b, false) > SCR_W - 2) x = ax - 4 - text_w(b, false);
    text(b, x, y, false, C_MUTED, C_WHITE);
  }
  // Courbes
  for (int i = 0; i < fn; i++) {
    if (!FN[i]) continue;
    bool havePrev = false;
    int prev = 0;
    double prevY = 0;
    for (int c = 0; c < SCR_W; c++) {
      double x = xmin + c * (xmax - xmin) / (SCR_W - 1), y = fval(i, x);
      if (!isfinite(y)) { havePrev = false; continue; }
      int p = py(y);
      bool jump = havePrev && fabs(p - prev) > GH && ((y > ymax && prevY < ymin) || (y < ymin && prevY > ymax));
      if (havePrev && !jump) {
        int a = p < prev ? p : prev, z = p < prev ? prev : p;
        fill(c, a, 2, z - a + 2, FCOL[i]);
      } else {
        fill(c, p, 2, 2, FCOL[i]);
      }
      havePrev = true;
      prev = p;
      prevY = y;
    }
  }
  // Curseur
  if (fn > 0) {
    double y = fval(cf, cx);
    int x = px(cx);
    for (int yy = GY0; yy < GY1; yy += 4) fill(x, yy, 1, 2, C_AXIS);
    if (isfinite(y)) {
      int yp = py(y);
      fill_round(x - 4, yp - 4, 9, 9, 4, FCOL[cf]);
      fill_round(x - 2, yp - 2, 5, 5, 2, C_WHITE);
    }
  }
  ui_noclip();
  draw_banner();
}

static void follow_cursor(void) {
  double w = xmax - xmin;
  if (cx < xmin) { xmin = cx - w / 4; xmax = xmin + w; }
  if (cx > xmax) { xmax = cx + w / 4; xmin = xmax - w; }
  double y = fval(cf, cx), h = ymax - ymin;
  if (isfinite(y) && (y < ymin || y > ymax)) {
    ymin = y - h / 2;
    ymax = y + h / 2;
  }
}

static void zoom(double k) {
  double y = fval(cf, cx), yc = isfinite(y) && y > ymin && y < ymax ? y : (ymin + ymax) / 2;
  xmin = cx - (cx - xmin) * k;
  xmax = cx + (xmax - cx) * k;
  ymin = yc - (yc - ymin) * k;
  ymax = yc + (ymax - yc) * k;
}

static bool read_value(const char *title, const char *label, double *v) {
  char b[64];
  fmt_double(*v, b, 10);
  if (!prompt(title, label, b, sizeof b)) return false;
  arena_t ar = {g_work.c, WORK_SIZE, 0};
  node_t *n = parse(b, &ar);
  num_t r = eval_exact(n, nq(0, 1), g_settings.angle);
  double d = ntod(r);
  if (!n || r.k == NK_ERR || !isfinite(d)) {
    toast("Valeur incorrecte");
    ui_sleep(900);
    return false;
  }
  *v = d;
  return true;
}

static void window_menu(void) {
  int sel = 0;
  for (;;) {
    double *vals[4] = {&xmin, &xmax, &ymin, &ymax};
    static const char *const names[4] = {"Xmin", "Xmax", "Ymin", "Ymax"};
    char rows[4][48], v[32];
    const char *items[4];
    for (int i = 0; i < 4; i++) {
      fmt_double(*vals[i], v, 7);
      snprintf(rows[i], sizeof rows[i], "%s = %s", names[i], v);
      items[i] = rows[i];
    }
    draw_graph();
    sel = menu("R" E_AIGU "glage de la fen" "e\xcc\x82" "tre", items, 4, sel);
    if (sel < 0) return;
    double nv = *vals[sel];
    char lab[8];
    snprintf(lab, sizeof lab, "%s=", names[sel]);
    draw_graph();
    if (read_value(names[sel], lab, &nv)) {
      double old = *vals[sel];
      *vals[sel] = nv;
      if (xmin >= xmax || ymin >= ymax) {
        *vals[sel] = old;
        draw_graph();
        toast("Il faut min < max");
        ui_sleep(900);
      }
    }
  }
}

// Zéro ou extremum suivant à droite du curseur
static bool find_next(bool extremum, double *out, const char **kind) {
  const int N = 480;
  double a = cx + (xmax - xmin) / 2000, b = xmax, h = (b - a) / N;
  double x0 = a, y0 = fval(cf, a), y1 = fval(cf, a + h);
  for (int k = 1; k < N; k++) {
    double x1 = a + k * h, x2 = x1 + h, y2 = fval(cf, x2);
    if (!extremum) {
      if (isfinite(y0) && isfinite(y1) && (y0 == 0 || y0 * y1 < 0)) {
        if (y0 == 0) { *out = x0; return true; }
        double lo = x0, hi = x1, flo = y0;
        for (int it = 0; it < 80; it++) {
          double m = (lo + hi) / 2, fm = fval(cf, m);
          if (!isfinite(fm)) return false;
          if ((fm < 0) == (flo < 0)) { lo = m; flo = fm; } else hi = m;
        }
        // écarte les fausses racines (asymptote verticale)
        double r = (lo + hi) / 2;
        if (fabs(fval(cf, r)) > 1e-6 * (1 + fabs(y0) + fabs(y1))) { x0 = x1; y0 = y1; y1 = y2; continue; }
        *out = r;
        return true;
      }
    } else if (isfinite(y0) && isfinite(y1) && isfinite(y2) && (y1 - y0) * (y2 - y1) < 0) {
      bool isMax = y1 > y0;
      double lo = x0, hi = x2, g = 0.6180339887498949;
      for (int it = 0; it < 100; it++) {
        double m1 = hi - g * (hi - lo), m2 = lo + g * (hi - lo);
        double f1 = fval(cf, m1), f2 = fval(cf, m2);
        if (isMax ? f1 > f2 : f1 < f2) hi = m2; else lo = m1;
      }
      *out = (lo + hi) / 2;
      *kind = isMax ? "Maximum" : "Minimum";
      return true;
    }
    x0 = x1;
    y0 = y1;
    y1 = y2;
  }
  return false;
}

static void graph_menu(void) {
  static const char *const items[] = {"Zoom automatique", "Repe" "\xcc\x80" "re orthonorme" "\xcc\x81", "R" E_AIGU "glage de la fen" "e\xcc\x82" "tre", "Aller a" "\xcc\x80" " x = ...", "Ze" "\xcc\x81" "ro suivant", "Extremum suivant"};
  int c = menu("Graphique", items, 6, 0);
  switch (c) {
    case 0: auto_zoom(); break;
    case 1: ortho(); break;
    case 2: window_menu(); break;
    case 3: {
      double v = cx;
      draw_graph();
      if (read_value("Aller a" "\xcc\x80", "x=", &v)) { cx = v; note = NULL; follow_cursor(); }
      break;
    }
    case 4: case 5: {
      double r;
      const char *kind = "Ze" "\xcc\x81" "ro";
      if (find_next(c == 5, &r, &kind)) {
        cx = fabs(r) < (xmax - xmin) * 1e-7 ? 0 : r;
        note = kind;
        follow_cursor();
      } else {
        draw_graph();
        toast(c == 4 ? "Aucun ze" "\xcc\x81" "ro trouve" "\xcc\x81" : "Aucun extremum trouve" "\xcc\x81");
        ui_sleep(1100);
      }
      break;
    }
    default: break;
  }
}

/* ---------- tableau ---------- */

#define TROWS 8
static void draw_table(void) {
  ui_clip(0, CY, SCR_W, SCR_H - CY);
  fill(0, CY, SCR_W, SCR_H - CY, C_WHITE);
  int cols = 1 + fn, cw = SCR_W / cols, y = CY;
  fill(0, y, SCR_W, 22, C_BG2);
  text_center("x", cw / 2, y + 2, true, C_INK, C_BG2);
  char b[32];
  for (int i = 0; i < fn; i++) {
    snprintf(b, sizeof b, "%c(x)", FNAME[i]);
    text_center(b, cw * (i + 1) + cw / 2, y + 4, false, FCOL[i], C_BG2);
  }
  fill(0, y + 22, SCR_W, 1, C_LINE);
  y += 23;
  for (int r = 0; r < TROWS; r++, y += 22) {
    double x = tstart + r * tstep;
    bool s = !on_tabs && r == trow;
    color_t bg = s ? C_ACC_L : (r & 1 ? C_ACC_LL : C_WHITE);
    fill(0, y, SCR_W, 22, bg);
    for (int c = 0; c < cols; c++) {
      double v = c == 0 ? x : fval(c - 1, x);
      int sig = 7;
      do {
        if (isfinite(v)) fmt_double(fabs(v) < 1e-12 ? 0 : v, b, sig);
        else strcpy(b, "non d" E_AIGU "f.");
        sig--;
      } while (text_w(b, false) > cw - 6 && sig > 2);
      text_right(b, cw * (c + 1) - 4, y + 4, false, C_INK, bg);
      if (c > 0) fill(cw * c, y, 1, 22, C_LINE);
    }
  }
  if (fn == 0) text_center("Ajoutez une fonction dans Expressions", SCR_W / 2, CY + 120, false, C_MUTED, C_WHITE);
  ui_noclip();
}

static void table_menu(void) {
  static const char *const items[] = {"De" "\xcc\x81" "but du tableau", "Pas"};
  int c = menu("Tableau", items, 2, 0);
  draw_table();
  if (c == 0) read_value("De" "\xcc\x81" "but", "x=", &tstart);
  if (c == 1) {
    double s = tstep;
    if (read_value("Pas", "pas=", &s) && s > 0) tstep = s;
  }
}

/* ---------- application ---------- */

static void draw_content(void) {
  if (tab == 0) draw_list();
  else if (tab == 1) {
    if (need_auto) {
      auto_zoom();
      need_auto = false;
    }
    draw_graph();
  } else draw_table();
}

static void draw_all(void) {
  status_bar("GRAPHEUR");
  tabs(TABS, 3, tab, on_tabs);
  draw_content();
}

void app_grapheur(void) {
  _Static_assert(sizeof(graph_state_t) + 8 + FMAX * FA_SIZE <= APP_SIZE, "g_app trop petit");
  if (!app_load("grapheur", sizeof(graph_state_t))) {
    xmin = -10; xmax = 10; ymin = -6; ymax = 6;
    tstart = 0; tstep = 1;
    need_auto = true;
  }
  for (int i = 0; i < FMAX; i++) FN[i] = NULL;
  for (int i = 0; i < fn; i++) compile(i);
  note = NULL;
  on_tabs = fn == 0 ? false : on_tabs;
  draw_all();
  for (;;) {
    ev_t ev = next_event(-1);
    if (ev == K_SHIFT || ev == K_ALPHA || ev == K_ALPHA_LOCK) {
      status_bar("GRAPHEUR");
      continue;
    }
    if (on_tabs) {
      if (ev == K_LEFT && tab > 0) tab--;
      else if (ev == K_RIGHT && tab < 2) tab++;
      else if (ev == K_DOWN || ev == K_OK || ev == K_EXE) on_tabs = false;
      else if (ev == K_BACK) return;
      draw_all();
      continue;
    }
    if (tab == 0) {
      int rows = fn < FMAX ? fn + 1 : fn;
      if (ev == K_UP) {
        if (lsel > 0) lsel--;
        else on_tabs = true;
      } else if (ev == K_DOWN) {
        if (lsel < rows - 1) lsel++;
      } else if (ev == K_OK || ev == K_EXE) {
        if (edit_function(lsel) && lsel == fn - 1 && fn < FMAX) lsel = fn;
      } else if (ev == K_BACKSPACE || ev == K_CLEAR) {
        if (lsel < fn) delete_function(lsel);
      } else if (ev == K_BACK) {
        on_tabs = true;
      } else if (ev != K_LEFT && ev != K_RIGHT && ev != K_TOOLBOX && ev != K_VAR) {
        // Une touche de saisie ouvre directement l'édition
        if (lsel <= fn && (lsel < fn || fn < FMAX)) {
          editor_t tmp;
          ed_clear(&tmp);
          if (ed_key(&tmp, ev) && tmp.len) {
            char save[ED_MAX + 1];
            strcpy(save, lsel < fn ? FS[lsel] : "");
            if (lsel == fn) FS[lsel][0] = 0;
            // pré-remplit l'édition avec la touche
            int n = fn;
            strcpy(FS[lsel], tmp.buf);
            if (lsel == fn) fn++;
            bool ok = edit_function(lsel);
            if (!ok) {
              strcpy(FS[lsel], save);
              fn = n;
              if (lsel < fn) compile(lsel);
            }
          }
        }
      }
      if (lsel > (fn < FMAX ? fn : fn - 1)) lsel = fn < FMAX ? fn : fn - 1;
      if (lsel < 0) lsel = 0;
      draw_all();
      continue;
    }
    if (tab == 1) {
      double step = nice_step(xmax - xmin, 80);
      if (fn == 0) {
        if (ev == K_UP || ev == K_BACK) on_tabs = true;
        draw_all();
        continue;
      }
      switch (ev) {
        case K_LEFT: cx = round(cx / step) * step - step; note = NULL; follow_cursor(); break;
        case K_RIGHT: cx = round(cx / step) * step + step; note = NULL; follow_cursor(); break;
        case K_UP:
          if (cf > 0) { cf--; follow_cursor(); }
          else on_tabs = true;
          note = NULL;
          break;
        case K_DOWN:
          if (cf < fn - 1) { cf++; follow_cursor(); note = NULL; }
          break;
        case K_PLUS: zoom(1 / 1.5); break;
        case K_MINUS: zoom(1.5); break;
        case K_OK: case K_EXE: case K_TOOLBOX: graph_menu(); break;
        case K_BACK: tab = 0; break;
        default: break;
      }
      draw_all();
      continue;
    }
    // Tableau
    switch (ev) {
      case K_UP:
        if (trow > 0) trow--;
        else on_tabs = true;
        break;
      case K_DOWN:
        if (trow < TROWS - 1) trow++;
        else tstart += tstep;
        break;
      case K_OK: case K_EXE: case K_TOOLBOX: table_menu(); break;
      case K_BACK: on_tabs = true; break;
      default: break;
    }
    draw_all();
  }
}
