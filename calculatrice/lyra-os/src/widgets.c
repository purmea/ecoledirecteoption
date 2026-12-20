// Lyra : éléments d'interface partagés (saisie de nombres, listes, tableaux, repères).
#include "compat.h"
#include "widgets.h"

#include <math.h>
#include <string.h>

#include "editor.h"
#include "expr.h"
#include "lyra.h"

/* ---------- nombres ---------- */

void fmt_num(double v, char *out, int sig) {
  if (isnan(v)) { strcpy(out, "non d" E_AIGU "fini"); return; }
  if (isinf(v)) { strcpy(out, v > 0 ? "\xe2\x88\x9e" : "-\xe2\x88\x9e"); return; }
  if (v == 0) v = 0;  // -0
  fmt_double(v, out, sig);
}

void fmt_fit(double v, char *out, int width) {
  int sig = 7;
  do {
    fmt_num(v, out, sig);
    sig--;
  } while (text_w(out, false) > width && sig > 1);
}

double eval_text(const char *s) {
  char buf[2048];
  arena_t ar = {buf, sizeof buf, 0};
  node_t *n = parse(s, &ar);
  if (!n || uses_x(n)) return NAN;
  num_t r = eval_exact(n, nq(0, 1), g_settings.angle);
  if (r.k == NK_ERR) return NAN;
  return ntod(r);
}

bool input_number(const char *title, const char *label, double *v) {
  char b[64] = "";
  if (isfinite(*v)) fmt_num(*v, b, 10);
  if (!prompt(title, label, b, sizeof b)) return false;
  double d = eval_text(b);
  if (!isfinite(d)) {
    message("Valeur incorrecte");
    return false;
  }
  *v = d;
  return true;
}

bool input_int(const char *title, const char *label, int *v, int lo, int hi) {
  double d = *v;
  if (!input_number(title, label, &d)) return false;
  if (d != floor(d) || d < lo || d > hi) {
    char m[64];
    snprintf(m, sizeof m, "Entier de %d " A_GRAVE " %d attendu", lo, hi);
    message(m);
    return false;
  }
  *v = (int)d;
  return true;
}

/* ---------- écrans ---------- */

void content_clear(int y0) { fill(0, y0, SCR_W, SCR_H - y0, C_BG2); }

void hint(const char *s, color_t bg) {
  fill(0, SCR_H - 18, SCR_W, 18, bg);
  text(s, 8, SCR_H - 17, false, C_MUTED, bg);
}

void message(const char *s) {
  toast(s);
  ui_sleep(1000);
}

void info_box(const char *title, const char *body) {
  int lines = 1;
  for (const char *p = body; *p; p++) lines += *p == '\n';
  int w = SCR_W - 30, h = 30 + lines * 16 + 22;
  if (h > SCR_H - SB_H - 8) h = SCR_H - SB_H - 8;
  int x = 15, y = SB_H + (SCR_H - SB_H - h) / 2;
  fill_round(x - 1, y - 1, w + 2, h + 2, 7, C_AXIS);
  fill_round(x, y, w, h, 6, C_WHITE);
  text(title, x + 10, y + 4, false, C_ACC_D, C_WHITE);
  fill(x, y + 21, w, 1, C_LINE);
  char line[64];
  int ly = y + 28;
  const char *p = body;
  while (*p && ly < y + h - 30) {
    int k = 0;
    while (*p && *p != '\n' && k < 62) line[k++] = *p++;
    line[k] = 0;
    if (*p == '\n') p++;
    text(line, x + 10, ly, false, C_INK, C_WHITE);
    ly += 16;
  }
  text("OK : fermer", x + 10, y + h - 18, false, C_MUTED, C_WHITE);
  for (;;) {
    ev_t e = next_event(-1);
    if (e == K_OK || e == K_EXE || e == K_BACK) return;
  }
}

/* ---------- liste ---------- */

void list_draw(int y0, int y1, int n, int sel, int *top, row_fn get, void *ctx, bool big) {
  int rh = big ? 28 : 20;
  int rows = (y1 - y0 - 2) / rh;
  if (rows < 1) rows = 1;
  if (sel >= 0) {
    if (sel < *top) *top = sel;
    if (sel >= *top + rows) *top = sel - rows + 1;
  }
  if (*top > n - rows) *top = n - rows > 0 ? n - rows : 0;
  int shown = n - *top < rows ? n - *top : rows;
  if (shown <= 0) return;
  fill_round(6, y0, SCR_W - 12, shown * rh + 2, 6, C_LINE);
  char label[64], value[64];
  for (int k = 0; k < shown; k++) {
    int i = *top + k, y = y0 + 1 + k * rh;
    bool s = i == sel;
    color_t bg = s ? C_ACC_L : C_WHITE;
    fill(7, y, SCR_W - 14, rh - 1, bg);
    if (s) fill(7, y, 3, rh - 1, C_ACC);
    label[0] = value[0] = 0;
    get(i, label, value, ctx);
    if (big) {
      text(label, 16, y + 5, true, C_INK, bg);
      text_right(value, SCR_W - 16, y + 7, false, s ? C_ACC_D : C_MUTED, bg);
    } else {
      text(label, 14, y + 3, false, C_INK, bg);
      text_right(value, SCR_W - 14, y + 3, false, s ? C_ACC_D : C_INK, bg);
    }
  }
  if (*top > 0) fill(SCR_W - 9, y0 + 3, 2, 10, C_ACC);
  if (*top + shown < n) fill(SCR_W - 9, y0 + shown * rh - 10, 2, 10, C_ACC);
}

bool list_nav(ev_t e, int n, int *sel) {
  if (e == K_UP) {
    if (*sel <= 0) return false;
    (*sel)--;
    return true;
  }
  if (e == K_DOWN) {
    if (*sel < n - 1) (*sel)++;
    return true;
  }
  return false;
}

/* ---------- tableau de résultats ---------- */

void vtable_draw(int y0, int y1, int nrows, int ncols, int sel, int *top, const char *const *heads,
                 const color_t *colors, cell_fn get, void *ctx) {
  const int rh = 20;
  int lw = ncols == 1 ? 170 : SCR_W - 6 - ncols * 62;
  int cw = ncols ? (SCR_W - 6 - lw) / ncols : 0;
  fill(0, y0, SCR_W, y1 - y0, C_WHITE);
  fill(0, y0, SCR_W, rh, C_BG2);
  for (int c = 0; c < ncols; c++) text_center(heads[c], lw + c * cw + cw / 2, y0 + 3, false, colors[c], C_BG2);
  fill(0, y0 + rh - 1, SCR_W, 1, C_LINE);
  int rows = (y1 - y0 - rh) / rh;
  if (sel >= 0) {
    if (sel < *top) *top = sel;
    if (sel >= *top + rows) *top = sel - rows + 1;
  }
  if (*top > nrows - rows) *top = nrows - rows > 0 ? nrows - rows : 0;
  char label[64], value[64];
  for (int k = 0; k < rows && *top + k < nrows; k++) {
    int i = *top + k, y = y0 + rh + k * rh;
    bool s = i == sel;
    color_t bg = s ? C_ACC_L : (i & 1 ? C_ACC_LL : C_WHITE);
    fill(0, y, SCR_W, rh, bg);
    if (s) fill(0, y, 3, rh, C_ACC);
    label[0] = 0;
    get(i, -1, label, value, ctx);
    text(label, 6, y + 3, false, C_INK, bg);
    for (int c = 0; c < ncols; c++) {
      value[0] = 0;
      get(i, c, label, value, ctx);
      text_right(value, lw + (c + 1) * cw - 2, y + 3, false, C_INK, bg);
    }
  }
  if (*top > 0) fill(SCR_W - 3, y0 + rh + 2, 2, 10, C_ACC);
  if (*top + rows < nrows) fill(SCR_W - 3, y1 - 12, 2, 10, C_ACC);
}

/* ---------- tableau de données ---------- */

#define DT_CW 80
#define DT_RH 20

bool dt_row_ok(const series_t *s, int i) { return i < s->n && !isnan(s->v[0][i]) && !isnan(s->v[1][i]); }

static int dt_rows(int y0) { return (SCR_H - 18 - y0 - DT_RH) / DT_RH; }

void dt_draw(dtable_t *t, int y0, bool focused) {
  int ncol = 2 * t->nser, vis = SCR_W / DT_CW;
  int c = *t->c, r = *t->r;
  if (c < *t->first) *t->first = c;
  if (c >= *t->first + vis) *t->first = c - vis + 1;
  int rows = dt_rows(y0);
  if (r < *t->top) *t->top = r;
  if (r >= *t->top + rows) *t->top = r - rows + 1;
  fill(0, y0, SCR_W, SCR_H - y0, C_WHITE);
  fill(0, y0, SCR_W, DT_RH, C_BG2);
  char b[32];
  for (int k = 0; k < vis && *t->first + k < ncol; k++) {
    int col = *t->first + k, x = k * DT_CW, s = col / 2;
    text_center(t->names[col], x + DT_CW / 2, y0 + 3, false, t->colors[s], C_BG2);
    if (k > 0) fill(x, y0, 1, SCR_H - 18 - y0, C_LINE);
    const series_t *se = &t->ser[s];
    for (int j = 0; j < rows; j++) {
      int row = *t->top + j, y = y0 + DT_RH + j * DT_RH;
      bool sel = focused && col == c && row == r;
      color_t bg = sel ? C_ACC_L : (row & 1 ? C_ACC_LL : C_WHITE);
      fill(x + (k > 0), y, DT_CW - (k > 0), DT_RH, bg);
      if (sel) fill(x + (k > 0), y, 2, DT_RH, C_ACC);
      if (row < se->n) {
        double v = se->v[col & 1][row];
        if (isnan(v)) strcpy(b, "-");
        else fmt_fit(v, b, DT_CW - 8);
        text_right(b, x + DT_CW - 4, y + 3, false, C_INK, bg);
      }
    }
  }
  fill(0, y0 + DT_RH - 1, SCR_W, 1, C_LINE);
  hint("OK : saisir  effacer : supprimer  outils", C_WHITE);
}

static void dt_delete(series_t *s, int i) {
  if (i >= s->n) return;
  for (int k = i; k < s->n - 1; k++) {
    s->v[0][k] = s->v[0][k + 1];
    s->v[1][k] = s->v[1][k + 1];
  }
  s->n--;
}

static void dt_sort(series_t *s) {
  for (int a = 1; a < s->n; a++) {
    double x = s->v[0][a], y = s->v[1][a];
    int b = a - 1;
    while (b >= 0 && (isnan(s->v[0][b]) || s->v[0][b] > x)) {
      s->v[0][b + 1] = s->v[0][b];
      s->v[1][b + 1] = s->v[1][b];
      b--;
    }
    s->v[0][b + 1] = x;
    s->v[1][b + 1] = y;
  }
}

int dt_key(dtable_t *t, ev_t e, int y0, void (*redraw)(void)) {
  int ncol = 2 * t->nser;
  int *c = t->c, *r = t->r;
  series_t *s = &t->ser[*c / 2];
  int maxr = s->n < DT_MAX ? s->n : DT_MAX - 1;
  switch (e) {
    case K_UP:
      if (*r == 0) return DT_UP;
      (*r)--;
      return DT_DONE;
    case K_DOWN:
      if (*r < maxr) (*r)++;
      return DT_DONE;
    case K_LEFT:
      if (*c > 0) (*c)--;
      break;
    case K_RIGHT:
      if (*c < ncol - 1) (*c)++;
      break;
    case K_BACKSPACE:
      dt_delete(s, *r);
      break;
    case K_TOOLBOX: {
      static const char *const items[] = {"Effacer la s" E_AIGU "rie", "Trier par la 1re colonne",
                                          "Effacer toutes les s" E_AIGU "ries"};
      int k = menu("Donn" E_AIGU "es", items, 3, 0);
      if (k == 0) s->n = 0;
      if (k == 1) dt_sort(s);
      if (k == 2)
        for (int i = 0; i < t->nser; i++) t->ser[i].n = 0;
      if (k == 0 || k == 2) *r = 0;
      return DT_DONE;
    }
    default: {
      editor_t tmp;
      ed_clear(&tmp);
      bool typed = e != K_OK && e != K_EXE;
      if (typed && (!ed_key(&tmp, e) || tmp.len == 0)) return DT_IGNORED;
      char buf[64] = "";
      if (!typed && *r < s->n && !isnan(s->v[*c & 1][*r])) fmt_num(s->v[*c & 1][*r], buf, 10);
      if (typed) strcpy(buf, tmp.buf);
      char prefix[16];
      snprintf(prefix, sizeof prefix, "%s=", t->names[*c]);
      for (;;) {
        if (!edit_bottom(prefix, buf, sizeof buf, redraw)) return DT_DONE;
        double v = eval_text(buf);
        if (isfinite(v)) {
          if (*r >= s->n) {
            if (s->n >= DT_MAX) return DT_DONE;
            *r = s->n;
            s->v[0][*r] = NAN;
            s->v[1][*r] = t->def2;
            s->n++;
          }
          s->v[*c & 1][*r] = v;
          if (*r < DT_MAX - 1) (*r)++;
          return DT_DONE;
        }
        if (redraw) redraw();
        message("Valeur incorrecte");
      }
    }
  }
  if (*r > t->ser[*c / 2].n) *r = t->ser[*c / 2].n;
  if (*r > DT_MAX - 1) *r = DT_MAX - 1;
  return DT_DONE;
}

/* ---------- saisie en bas de l'écran ---------- */

bool edit_bottom(const char *prefix, char *buf, int max, void (*redraw)(void)) {
  static const char *const items[] = {"abs(x)", "root(x,n)", "floor(x)", "ceil(x)", "round(x,n)", "e", "binomial(n,k)", "x!"};
  static const char *const ins[] = {"abs(", "root(", "floor(", "ceil(", "round(", "e", "binomial(", "!"};
  return edit_bottom_ex(prefix, buf, max, redraw, items, ins, 8);
}

typedef struct {
  editor_t *ed;
  const char *prefix;
  bool on;
} bottom_t;

static void bottom_draw(void *ctx) {
  bottom_t *b = ctx;
  fill(0, SCR_H - 34, SCR_W, 34, C_ACC_LL);
  fill(0, SCR_H - 34, SCR_W, 1, C_ACC);
  ed_draw(b->ed, 6, SCR_H - 26, SCR_W - 12, b->prefix, b->on, C_ACC_LL);
}

bool edit_bottom_ex(const char *prefix, char *buf, int max, void (*redraw)(void),
                    const char *const *items, const char *const *ins, int nitems) {
  editor_t ed;
  ed_set(&ed, buf);
  bool on = true;
  for (;;) {
    bottom_t b = {&ed, prefix, on};
    ui_area(0, SCR_H - 34, SCR_W, 34, bottom_draw, &b);
    ev_t ev = next_event(500);
    if (ev == EV_NONE) { on = !on; continue; }
    on = true;
    if (ev == K_BACK) {
      if (redraw) redraw();
      return false;
    }
    if (ev == K_EXE || ev == K_OK) {
      strncpy(buf, ed.buf, max - 1);
      buf[max - 1] = 0;
      return true;
    }
    if (ev == K_TOOLBOX) {
      int c = menu("Outils", items, nitems, 0);
      if (c >= 0) ed_insert(&ed, ins[c]);
      if (redraw) redraw();
      continue;
    }
    ed_key(&ed, ev);
  }
}

/* ---------- repère ---------- */

double pl_step(double range, double target) {
  if (!(range > 0)) return 1;
  double raw = range / target, mag = pow(10, floor(log10(raw))), r = raw / mag;
  return (r < 1.5 ? 1 : r < 3 ? 2 : r < 7 ? 5 : 10) * mag;
}

int pl_x(const plot_t *p, double x) {
  double v = (x - p->xmin) / (p->xmax - p->xmin) * (SCR_W - 1);
  if (v < -10000) v = -10000;
  if (v > 10000) v = 10000;
  return (int)lround(v);
}

int pl_y(const plot_t *p, double y) {
  double v = p->y0 + (p->ymax - y) / (p->ymax - p->ymin) * (p->y1 - p->y0 - 1);
  if (v < -10000) v = -10000;
  if (v > 10000) v = 10000;
  return (int)lround(v);
}

double pl_xv(const plot_t *p, int px) { return p->xmin + px * (p->xmax - p->xmin) / (SCR_W - 1); }

void pl_fit(double lo, double hi, double margin, double *a, double *b) {
  if (!isfinite(lo) || !isfinite(hi)) { *a = -10; *b = 10; return; }
  if (hi - lo < 1e-12 * (fabs(lo) + fabs(hi)) || hi == lo) {
    double d = fabs(lo) > 0 ? fabs(lo) * 0.5 : 1;
    lo -= d;
    hi += d;
  }
  double m = (hi - lo) * margin;
  *a = lo - m;
  *b = hi + m;
}

void pl_frame(const plot_t *p, bool grid) {
  int h = p->y1 - p->y0;
  ui_clip(0, p->y0, SCR_W, h);
  fill(0, p->y0, SCR_W, h, C_WHITE);
  double xs = pl_step(p->xmax - p->xmin, 8), ys = pl_step(p->ymax - p->ymin, 6);
  if (grid) {
    for (double g = ceil(p->xmin / xs) * xs; g <= p->xmax; g += xs) fill(pl_x(p, g), p->y0, 1, h, C_GRID);
    for (double g = ceil(p->ymin / ys) * ys; g <= p->ymax; g += ys) fill(0, pl_y(p, g), SCR_W, 1, C_GRID);
  }
  int ax = pl_x(p, 0), ay = pl_y(p, 0);
  bool xin = p->ymin < 0 && p->ymax > 0, yin = p->xmin < 0 && p->xmax > 0;
  if (xin) fill(0, ay, SCR_W, 1, C_AXIS);
  if (yin) fill(ax, p->y0, 1, h, C_AXIS);
  char b[24];
  int ly = xin ? ay + 3 : p->y1 - 16;
  if (ly > p->y1 - 16) ly = ay - 16;
  int last = -100;
  for (double g = ceil(p->xmin / xs) * xs; g <= p->xmax; g += xs) {
    if (fabs(g) < xs / 2 && yin) continue;
    fmt_num(fabs(g) < xs * 1e-9 ? 0 : g, b, 4);
    int w = text_w(b, false), x = pl_x(p, g) - w / 2;
    if (x < 2 || x + w > SCR_W - 2 || x < last + 6) continue;
    text(b, x, ly, false, C_MUTED, C_WHITE);
    last = x + w;
  }
  int lx = yin ? ax + 4 : 4;
  for (double g = ceil(p->ymin / ys) * ys; g <= p->ymax; g += ys) {
    if (fabs(g) < ys / 2 && xin) continue;
    fmt_num(fabs(g) < ys * 1e-9 ? 0 : g, b, 4);
    int y = pl_y(p, g) - 7;
    if (y < p->y0 + 1 || y + 14 > p->y1 - 1) continue;
    int x = lx;
    if (x + text_w(b, false) > SCR_W - 2) x = ax - 4 - text_w(b, false);
    text(b, x, y, false, C_MUTED, C_WHITE);
  }
  ui_noclip();
}

void pl_curve(const plot_t *p, double (*f)(void *, double), void *ctx, color_t c) {
  ui_clip(0, p->y0, SCR_W, p->y1 - p->y0);
  int h = p->y1 - p->y0;
  bool have = false;
  int prev = 0;
  double prevY = 0;
  for (int px = 0; px < SCR_W; px++) {
    double y = f(ctx, pl_xv(p, px));
    if (!isfinite(y)) { have = false; continue; }
    int q = pl_y(p, y);
    bool jump = have && (q > prev ? q - prev : prev - q) > h && ((y > p->ymax && prevY < p->ymin) || (y < p->ymin && prevY > p->ymax));
    if (have && !jump) {
      int a = q < prev ? q : prev, z = q < prev ? prev : q;
      fill(px, a, 2, z - a + 2, c);
    } else {
      fill(px, q, 2, 2, c);
    }
    have = true;
    prev = q;
    prevY = y;
  }
  ui_noclip();
}

void pl_dot(int x, int y, int r, color_t c) { fill_round(x - r, y - r, 2 * r + 1, 2 * r + 1, r, c); }

void pl_banner(int y, const char *left, const char *right, color_t fg) {
  fill(0, y, SCR_W, SCR_H - y, C_ACC_LL);
  fill(0, y, SCR_W, 1, C_LINE);
  if (left) text(left, 6, y + 3, false, fg, C_ACC_LL);
  if (right) text_right(right, SCR_W - 6, y + 3, false, C_ACC_D, C_ACC_LL);
}
