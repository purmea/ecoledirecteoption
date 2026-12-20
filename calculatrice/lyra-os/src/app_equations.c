// Lyra : application Équations (systèmes linéaires, polynômes, résolution numérique).
#include "compat.h"

#include <math.h>
#include <string.h>

#include "editor.h"
#include "expr.h"
#include "layout.h"
#include "lyra.h"
#include "widgets.h"
#include "work.h"

enum { E_SYS2, E_SYS3, E_DEG2, E_DEG3, E_SOLVE, E_COUNT };
static const char *const MODES[E_COUNT] = {
    "Syst" E_GRAVE "me " A_GRAVE " 2 inconnues", "Syst" E_GRAVE "me " A_GRAVE " 3 inconnues",
    "Polyn" "\xc3\xb4" "me du second degr" E_AIGU, "Polyn" "\xc3\xb4" "me du troisi" E_GRAVE "me degr" E_AIGU,
    E_MAJ_AIGU "quation f(x) = g(x)"};

typedef struct {
  int screen;  // 0 : choix, 1 : données, 2 : solutions
  int mode, msel;
  num_t sys[3][4];
  num_t poly[4];
  char eq[ED_MAX + 1];
  double lo, hi;
  int r, c;  // case choisie (système) ou ligne (autres)
  int rsel, rtop;
  bool init;
} eq_state_t;
#define ES ((eq_state_t *)g_app.c)

static void title(void) { status_bar(E_MAJ_AIGU "QUATIONS"); }

static int nunk(void) { return ES->mode == E_SYS2 ? 2 : 3; }

/* ---------- résultats ---------- */

#define RMAX 12
typedef struct {
  int n;
  const char *note;  // message à la place des solutions
  char name[RMAX][16];
  dnode_t *lay[RMAX];
  double approx[RMAX];  // NAN : pas de valeur approchée à afficher
  char extra[RMAX][40]; // texte (solutions complexes ou numériques)
} sol_t;

static arena_t s_ar;

static void add_exact(sol_t *s, const char *name, num_t v) {
  if (s->n >= RMAX) return;
  int i = s->n++;
  strcpy(s->name[i], name);
  s->lay[i] = lay_num(v, &s_ar);
  s->approx[i] = (v.k == NK_Q && v.d == 1) || v.k == NK_D || v.k == NK_ERR ? NAN : ntod(v);
  s->extra[i][0] = 0;
}

static void add_text(sol_t *s, const char *name, const char *txt) {
  if (s->n >= RMAX) return;
  int i = s->n++;
  strcpy(s->name[i], name);
  s->lay[i] = NULL;
  s->approx[i] = NAN;
  strncpy(s->extra[i], txt, 39);
  s->extra[i][39] = 0;
}

static void add_layout(sol_t *s, const char *name, dnode_t *d, double approx) {
  if (s->n >= RMAX) return;
  int i = s->n++;
  strcpy(s->name[i], name);
  s->lay[i] = d;
  s->approx[i] = approx;
  s->extra[i][0] = 0;
}

static bool is_zero(num_t a) { return a.k != NK_ERR && nzero(a); }

// Système linéaire par élimination de Gauss en calcul exact
static void solve_system(sol_t *s) {
  int n = nunk();
  num_t m[3][4];
  for (int i = 0; i < n; i++)
    for (int j = 0; j < n; j++) m[i][j] = ES->sys[i][j];
  for (int i = 0; i < n; i++) m[i][n] = ES->sys[i][3];
  int row = 0, where[3] = {-1, -1, -1};
  for (int col = 0; col < n && row < n; col++) {
    int piv = -1;
    double best = 0;
    for (int i = row; i < n; i++) {
      double v = fabs(ntod(m[i][col]));
      if (!is_zero(m[i][col]) && v > best) { best = v; piv = i; }
    }
    if (piv < 0) continue;
    for (int j = 0; j <= n; j++) { num_t t = m[row][j]; m[row][j] = m[piv][j]; m[piv][j] = t; }
    for (int i = 0; i < n; i++) {
      if (i == row || is_zero(m[i][col])) continue;
      num_t f = ndiv(m[i][col], m[row][col]);
      for (int j = col; j <= n; j++) {
        m[i][j] = nsub(m[i][j], nmul(f, m[row][j]));
        if (m[i][j].k == NK_D && fabs(m[i][j].v) < 1e-12) m[i][j] = nq(0, 1);
      }
    }
    where[col] = row++;
  }
  for (int i = row; i < n; i++)
    if (!is_zero(m[i][n])) { s->note = "Le syst" E_GRAVE "me n'a pas de solution."; return; }
  if (row < n) { s->note = "Le syst" E_GRAVE "me a une infinit" E_AIGU " de solutions."; return; }
  static const char *const V[] = {"x", "y", "z"};
  for (int c = 0; c < n; c++) {
    int r = where[c];
    char nm[8];
    snprintf(nm, sizeof nm, "%s", V[c]);
    add_exact(s, nm, nfinish(ndiv(m[r][n], m[r][c])));
  }
}

// p ± q·√ : layout « p + q » ou « p - q » (q positif), avec i éventuel
static dnode_t *lay_sum(num_t p, num_t q, bool minus, bool imag) {
  dnode_t *d = NULL;
  bool pz = is_zero(p);
  if (!pz) d = lay_num(p, &s_ar);
  dnode_t *qq = lay_num(q, &s_ar);
  if (imag) qq = lay_row2(qq, lay_text("i", &s_ar), &s_ar);
  if (pz) return minus ? lay_row2(lay_text("-", &s_ar), qq, &s_ar) : qq;
  d = lay_row2(d, lay_text(minus ? " - " : " + ", &s_ar), &s_ar);
  return lay_row2(d, qq, &s_ar);
}

static void quadratic(sol_t *s, num_t a, num_t b, num_t c, const char *n1, const char *n2, bool show_delta) {
  num_t delta = nsub(nmul(b, b), nmul(nq(4, 1), nmul(a, c)));
  if (show_delta) add_exact(s, "\xce\x94", delta);
  num_t two_a = nmul(nq(2, 1), a);
  num_t p = ndiv(nneg(b), two_a);
  double dd = ntod(delta);
  if (delta.k == NK_D && fabs(dd) < 1e-12 * (ntod(b) * ntod(b) + 1)) { delta = nq(0, 1); dd = 0; }
  if (is_zero(delta)) {
    add_exact(s, n1, p);
    return;
  }
  num_t sq = nsqrt(dd > 0 ? delta : nneg(delta));
  num_t q = ndiv(sq, two_a);
  if (ntod(q) < 0) q = nneg(q);
  double pv = ntod(p), qv = ntod(q);
  if (dd > 0) {
    if (p.k == NK_D || q.k == NK_D) {
      add_exact(s, n1, nd(pv - qv));
      add_exact(s, n2, nd(pv + qv));
    } else if (is_zero(p) || q.k == NK_Q) {
      add_exact(s, n1, nfinish(nsub(p, q)));
      add_exact(s, n2, nfinish(nadd(p, q)));
    } else {
      add_layout(s, n1, lay_sum(p, q, true, false), pv - qv);
      add_layout(s, n2, lay_sum(p, q, false, false), pv + qv);
    }
  } else {
    if (p.k == NK_D || q.k == NK_D) {
      char t[40], a1[20], a2[20];
      fmt_num(pv, a1, 7);
      fmt_num(qv, a2, 7);
      snprintf(t, sizeof t, "%s - %si", a1, a2);
      add_text(s, n1, t);
      snprintf(t, sizeof t, "%s + %si", a1, a2);
      add_text(s, n2, t);
    } else {
      add_layout(s, n1, lay_sum(p, q, true, true), NAN);
      add_layout(s, n2, lay_sum(p, q, false, true), NAN);
    }
  }
}

static bool int_coefs(const num_t *c, int n, int64_t *out) {
  for (int i = 0; i < n; i++) {
    if (c[i].k != NK_Q || c[i].d != 1 || c[i].n > 1000000 || c[i].n < -1000000) return false;
    out[i] = c[i].n;
  }
  return true;
}

static void cubic(sol_t *s) {
  num_t *c = ES->poly;
  if (is_zero(c[0])) { s->note = "Le coefficient a doit " E_GRAVE "tre non nul."; return; }
  // Racine rationnelle p/q (coefficients entiers) puis second degré exact
  int64_t k[4];
  if (int_coefs(c, 4, k) && k[3] != 0) {
    int64_t A = k[0] < 0 ? -k[0] : k[0], D = k[3] < 0 ? -k[3] : k[3];
    for (int64_t p = 1; p <= D; p++) {
      if (D % p) continue;
      for (int64_t q = 1; q <= A; q++) {
        if (A % q) continue;
        for (int sg = -1; sg <= 1; sg += 2) {
          num_t r = nq(sg * p, q);
          num_t v = nadd(nmul(nadd(nmul(nadd(nmul(c[0], r), c[1]), r), c[2]), r), c[3]);
          if (!is_zero(v)) continue;
          // division par (x - r) : a x² + (b + a r) x + (c + (b + a r) r)
          num_t b2 = nadd(c[1], nmul(c[0], r)), c2 = nadd(c[2], nmul(b2, r));
          add_exact(s, "x1", r);
          sol_t t;
          memset(&t, 0, sizeof t);
          quadratic(&t, c[0], b2, c2, "x2", "x3", false);
          for (int i = 0; i < t.n && s->n < RMAX; i++) {
            // racine double égale à r : pas de doublon
            s->lay[s->n] = t.lay[i];
            s->approx[s->n] = t.approx[i];
            strcpy(s->extra[s->n], t.extra[i]);
            snprintf(s->name[s->n], 16, "x%d", s->n + 1);
            s->n++;
          }
          return;
        }
      }
    }
  }
  if (int_coefs(c, 4, k) && k[3] == 0) {
    add_exact(s, "x1", nq(0, 1));
    sol_t t;
    memset(&t, 0, sizeof t);
    quadratic(&t, c[0], c[1], c[2], "x2", "x3", false);
    for (int i = 0; i < t.n; i++) {
      s->lay[s->n] = t.lay[i];
      s->approx[s->n] = t.approx[i];
      strcpy(s->extra[s->n], t.extra[i]);
      snprintf(s->name[s->n], 16, "x%d", s->n + 1);
      s->n++;
    }
    return;
  }
  // Méthode numérique (formules trigonométriques / de Cardan)
  double a = ntod(c[0]), b = ntod(c[1]) / a, cc = ntod(c[2]) / a, d = ntod(c[3]) / a;
  double p = cc - b * b / 3, q = 2 * b * b * b / 27 - b * cc / 3 + d;
  double disc = q * q / 4 + p * p * p / 27, sh = -b / 3;
  if (fabs(disc) < 1e-14 * (1 + fabs(q * q))) disc = 0;
  if (disc > 0) {
    double u = cbrt(-q / 2 + sqrt(disc)), v = cbrt(-q / 2 - sqrt(disc));
    add_exact(s, "x1", nd(u + v + sh));
    double re = -(u + v) / 2 + sh, im = fabs((u - v) * sqrt(3.0) / 2);
    char t[40], r1[20], r2[20];
    fmt_num(re, r1, 7);
    fmt_num(im, r2, 7);
    snprintf(t, sizeof t, "%s - %si", r1, r2);
    add_text(s, "x2", t);
    snprintf(t, sizeof t, "%s + %si", r1, r2);
    add_text(s, "x3", t);
  } else if (disc == 0) {
    double u = cbrt(-q / 2);
    add_exact(s, "x1", nd(2 * u + sh));
    if (u != 0) add_exact(s, "x2", nd(-u + sh));
  } else {
    double r = sqrt(-p / 3), phi = acos((-q / 2) / (r * r * r));
    for (int k2 = 0; k2 < 3; k2++) {
      char nm[4] = {'x', (char)('1' + k2), 0};
      add_exact(s, nm, nd(2 * r * cos((phi + 2 * M_PI * k2) / 3) + sh));
    }
  }
}

// f(x) = g(x) sur [lo, hi] : changements de signe de f - g puis dichotomie
static void solve_numeric(sol_t *s) {
  const char *eq = ES->eq;
  const char *sep = strchr(eq, '=');
  char left[ED_MAX + 1], right[ED_MAX + 1];
  if (sep) {
    memcpy(left, eq, sep - eq);
    left[sep - eq] = 0;
    strcpy(right, sep + 1);
  } else {
    strcpy(left, eq);
    strcpy(right, "0");
  }
  char abuf[3000];  // sur la pile : la pile fait 32 Ko
  arena_t ar = {abuf, sizeof abuf, 0};
  node_t *f = parse(left, &ar), *g = parse(right, &ar);
  if (!f || !g) { s->note = "Erreur de syntaxe dans l'" E_AIGU "quation."; return; }
  double lo = ES->lo, hi = ES->hi;
  const int N = 2000;
  double h = (hi - lo) / N;
  double x0 = lo, y0 = eval_d(f, lo, 0, g_settings.angle) - eval_d(g, lo, 0, g_settings.angle);
  int found = 0;
  for (int k = 1; k <= N && found < RMAX; k++) {
    double x1 = lo + k * h, y1 = eval_d(f, x1, 0, g_settings.angle) - eval_d(g, x1, 0, g_settings.angle);
    if (isfinite(y0) && isfinite(y1) && (y0 == 0 || y0 * y1 < 0)) {
      double a = x0, b = x1, fa = y0, r = a;
      if (y0 != 0) {
        for (int it = 0; it < 100; it++) {
          double m = (a + b) / 2, fm = eval_d(f, m, 0, g_settings.angle) - eval_d(g, m, 0, g_settings.angle);
          if ((fm < 0) == (fa < 0)) { a = m; fa = fm; } else b = m;
        }
        r = (a + b) / 2;
      }
      double fr = eval_d(f, r, 0, g_settings.angle) - eval_d(g, r, 0, g_settings.angle);
      if (fabs(fr) < 1e-6 * (1 + fabs(y0) + fabs(y1))) {
        if (fabs(r) < h * 1e-6) r = 0;
        char nm[8];
        snprintf(nm, sizeof nm, "x%d", found + 1);
        add_exact(s, nm, nd(r));
        found++;
      }
      if (y1 == 0) { k++; x1 = lo + k * h; y1 = eval_d(f, x1, 0, g_settings.angle) - eval_d(g, x1, 0, g_settings.angle); }
    }
    x0 = x1;
    y0 = y1;
  }
  if (!found) s->note = "Aucune solution trouv" E_AIGU "e sur l'intervalle.";
}

static void compute(sol_t *s) {
  memset(s, 0, sizeof *s);
  s_ar = (arena_t){g_work.c, 6000, 0};
  switch (ES->mode) {
    case E_SYS2: case E_SYS3: solve_system(s); break;
    case E_DEG2:
      if (is_zero(ES->poly[0])) { s->note = "Le coefficient a doit " E_GRAVE "tre non nul."; break; }
      quadratic(s, ES->poly[0], ES->poly[1], ES->poly[2], "x1", "x2", true);
      break;
    case E_DEG3: cubic(s); break;
    default: solve_numeric(s); break;
  }
}

/* ---------- écrans ---------- */

static void mode_row(int i, char *label, char *value, void *ctx) { strcpy(label, MODES[i]); }

static void cell_text(num_t v, char *out) { num_linear(v, out, 40); }

static void draw_system(void) {
  int n = nunk();
  static const char *const H3[] = {"x", "y", "z", "="};
  int cols = n + 1, cw = (SCR_W - 12) / cols, y0 = SB_H + 26;
  text(n == 2 ? "a\xc2\xb7x + b\xc2\xb7y = c" : "a\xc2\xb7x + b\xc2\xb7y + c\xc2\xb7z = d", 12, SB_H + 4, false, C_MUTED, C_BG2);
  fill_round(6, y0, SCR_W - 12, 22 + n * 30 + 2, 6, C_LINE);
  fill(7, y0 + 1, SCR_W - 14, 21, C_BG2);
  for (int j = 0; j < cols; j++) {
    const char *h = j == n ? "=" : H3[j];
    text_center(h, 6 + j * cw + cw / 2, y0 + 4, false, C_ACC_D, C_BG2);
  }
  char b[48];
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < cols; j++) {
      int x = 7 + j * cw, y = y0 + 22 + i * 30;
      bool s = ES->r == i && ES->c == j;
      color_t bg = s ? C_ACC_L : C_WHITE;
      fill(x, y, cw - (j == cols - 1 ? 2 : 1), 29, bg);
      if (s) fill(x, y, 3, 29, C_ACC);
      num_t v = ES->sys[i][j == n ? 3 : j];
      cell_text(v, b);
      int w = text_w(b, true) > cw - 10 ? 0 : 1;
      if (w) text_center(b, x + cw / 2, y + 5, true, C_INK, bg);
      else text_center(b, x + cw / 2, y + 7, false, C_INK, bg);
    }
  }
  hint("OK : modifier   EXE : r" E_AIGU "soudre", C_BG2);
}

static int prow_count(void) { return ES->mode == E_DEG2 ? 3 : ES->mode == E_DEG3 ? 4 : 3; }

static void prow(int i, char *label, char *value, void *ctx) {
  if (ES->mode == E_SOLVE) {
    if (i == 0) { strcpy(label, E_MAJ_AIGU "quation"); strncpy(value, ES->eq[0] ? ES->eq : "(vide)", 30); value[30] = 0; }
    if (i == 1) { strcpy(label, "Chercher x " A_GRAVE " partir de"); fmt_num(ES->lo, value, 8); }
    if (i == 2) { strcpy(label, "jusqu'" A_GRAVE); fmt_num(ES->hi, value, 8); }
    return;
  }
  label[0] = "abcd"[i];
  label[1] = 0;
  cell_text(ES->poly[i], value);
}

static void draw_data(void) {
  if (ES->mode <= E_SYS3) { draw_system(); return; }
  const char *h = ES->mode == E_DEG2 ? "a\xc2\xb7x\xc2\xb2 + b\xc2\xb7x + c = 0" : ES->mode == E_DEG3 ? "a\xc2\xb7x\xc2\xb3 + b\xc2\xb7x\xc2\xb2 + c\xc2\xb7x + d = 0" : "Exemple : x^2 = 2^x (variable x)";
  text(h, 12, SB_H + 4, false, C_MUTED, C_BG2);
  int top = 0;
  list_draw(SB_H + 22, SCR_H - 22, prow_count(), ES->r, &top, prow, 0, true);
  hint("OK : modifier   EXE : r" E_AIGU "soudre", C_BG2);
}

static void draw_solutions(void) {
  sol_t *s = (sol_t *)(g_work.c + 6000);
  compute(s);
  fill(0, SB_H, SCR_W, SCR_H - SB_H, C_WHITE);
  if (s->note) {
    text_center(s->note, SCR_W / 2, 100, false, C_INK, C_WHITE);
    return;
  }
  // hauteur de chaque ligne
  int h[RMAX];
  for (int i = 0; i < s->n; i++) {
    h[i] = 30;
    if (s->lay[i]) {
      lay_measure(s->lay[i], false);
      if (s->lay[i]->h + 10 > h[i]) h[i] = s->lay[i]->h + 10;
    }
  }
  if (ES->rsel >= s->n) ES->rsel = s->n - 1;
  if (ES->rsel < ES->rtop) ES->rtop = ES->rsel;
  for (;;) {
    int tot = 0;
    for (int i = ES->rtop; i <= ES->rsel; i++) tot += h[i];
    if (tot <= SCR_H - SB_H - 6 || ES->rtop >= ES->rsel) break;
    ES->rtop++;
  }
  int y = SB_H + 4;
  for (int i = ES->rtop; i < s->n && y < SCR_H; y += h[i], i++) {
    bool sel = i == ES->rsel;
    color_t bg = sel ? C_ACC_L : C_WHITE;
    fill(0, y, SCR_W, h[i], bg);
    fill(0, y + h[i] - 1, SCR_W, 1, C_LINE);
    char nm[24];
    snprintf(nm, sizeof nm, "%s =", s->name[i]);
    int mid = y + h[i] / 2;
    text(nm, 8, mid - 9, true, C_ACC_D, bg);
    int x = 8 + text_w(nm, true) + 8;
    if (s->lay[i]) {
      lay_draw(s->lay[i], x, mid - s->lay[i]->mid, false, C_INK, bg);
      if (isfinite(s->approx[i])) {
        char a[32], t[40];
        fmt_num(s->approx[i], a, 10);
        snprintf(t, sizeof t, "\xe2\x89\x88 %s", a);
        text_right(t, SCR_W - 8, mid - 9, true, C_MUTED, bg);
      }
    } else {
      text(s->extra[i], x, mid - 9, true, C_INK, bg);
    }
  }
}

static void redraw(void) {
  title();
  content_clear(SB_H);
  if (ES->screen == 0) {
    text("Choisir le type d'" E_AIGU "quation", 12, SB_H + 4, false, C_MUTED, C_BG2);
    int top = 0;
    list_draw(SB_H + 22, SCR_H - 4, E_COUNT, ES->msel, &top, mode_row, 0, true);
  } else if (ES->screen == 1) {
    draw_data();
  } else {
    draw_solutions();
  }
}

static bool edit_num(num_t *v, const char *prefix, ev_t first) {
  char buf[64] = "";
  if (first == K_OK || first == K_EXE) num_linear(*v, buf, sizeof buf);
  else {
    editor_t tmp;
    ed_clear(&tmp);
    if (!ed_key(&tmp, first) || !tmp.len) return false;
    strcpy(buf, tmp.buf);
  }
  for (;;) {
    if (!edit_bottom(prefix, buf, sizeof buf, redraw)) return false;
    char ab[2048];
    arena_t ar = {ab, sizeof ab, 0};
    node_t *n = parse(buf, &ar);
    num_t r = n && !uses_x(n) ? eval_exact(n, nq(0, 1), g_settings.angle) : nerr(ERR_SYNTAX);
    if (r.k != NK_ERR) {
      *v = r;
      return true;
    }
    redraw();
    message("Valeur incorrecte");
  }
}

static void data_key(ev_t e) {
  if (ES->mode <= E_SYS3) {
    int n = nunk();
    if (e == K_UP) { if (ES->r > 0) ES->r--; }
    else if (e == K_DOWN) { if (ES->r < n - 1) ES->r++; }
    else if (e == K_LEFT) { if (ES->c > 0) ES->c--; }
    else if (e == K_RIGHT) { if (ES->c < n) ES->c++; }
    else if (e == K_EXE) { ES->screen = 2; ES->rsel = 0; ES->rtop = 0; }
    else if (e == K_BACKSPACE || e == K_CLEAR) ES->sys[ES->r][ES->c == n ? 3 : ES->c] = nq(0, 1);
    else {
      static const char *const L3[] = {"a", "b", "c", "d"};
      char pre[16];
      snprintf(pre, sizeof pre, "%s%d=", ES->c == n ? L3[n] : L3[ES->c], ES->r + 1);
      edit_num(&ES->sys[ES->r][ES->c == n ? 3 : ES->c], pre, e);
    }
    return;
  }
  int n = prow_count();
  if (e == K_UP) { if (ES->r > 0) ES->r--; return; }
  if (e == K_DOWN) { if (ES->r < n - 1) ES->r++; return; }
  if (e == K_EXE && !(ES->mode == E_SOLVE && ES->r == 0 && !ES->eq[0])) {
    if (ES->mode == E_SOLVE && !(ES->lo < ES->hi)) { message("Il faut un intervalle non vide"); return; }
    ES->screen = 2;
    ES->rsel = 0;
    ES->rtop = 0;
    return;
  }
  if (ES->mode == E_SOLVE) {
    if (ES->r == 0) {
      char buf[ED_MAX + 1];
      strcpy(buf, ES->eq);
      if (e != K_OK && e != K_EXE) {
        editor_t tmp;
        ed_clear(&tmp);
        if (!ed_key(&tmp, e) || !tmp.len) return;
        strcpy(buf, tmp.buf);
      }
      if (edit_bottom("", buf, sizeof buf, redraw)) strcpy(ES->eq, buf);
    } else if (e == K_OK || e == K_EXE) {
      input_number(ES->r == 1 ? "D" E_AIGU "but" : "Fin", ES->r == 1 ? "de=" : A_GRAVE "=", ES->r == 1 ? &ES->lo : &ES->hi);
    }
    return;
  }
  if (e == K_BACKSPACE || e == K_CLEAR) { ES->poly[ES->r] = nq(0, 1); return; }
  char pre[4] = {"abcd"[ES->r], '=', 0};
  edit_num(&ES->poly[ES->r], pre, e);
}

void app_equations(void) {
  if (!app_load("equations", sizeof(eq_state_t)) || !ES->init) {
    memset(ES, 0, sizeof *ES);
    ES->init = true;
    // x + y + z = 6 ; 2y + 5z = -4 ; 2x + 5y - z = 27
    static const int8_t S0[3][4] = {{1, 1, 1, 6}, {0, 2, 5, -4}, {2, 5, -1, 27}};
    for (int i = 0; i < 3; i++)
      for (int j = 0; j < 4; j++) ES->sys[i][j] = nq(S0[i][j], 1);
    num_t p[4] = {nq(1, 1), nq(-1, 1), nq(-1, 1), nq(0, 1)};
    memcpy(ES->poly, p, sizeof p);
    strcpy(ES->eq, "x^2=2^x");
    ES->lo = -10;
    ES->hi = 10;
  }
  redraw();
  for (;;) {
    ev_t e = next_event(-1);
    if (e == K_SHIFT || e == K_ALPHA || e == K_ALPHA_LOCK) { title(); continue; }
    if (ES->screen == 0) {
      if (list_nav(e, E_COUNT, &ES->msel)) {
      } else if (e == K_BACK) return;
      else if (e == K_OK || e == K_EXE || e == K_RIGHT) {
        if (ES->mode != ES->msel) { ES->r = 0; ES->c = 0; }
        ES->mode = ES->msel;
        if (ES->mode == E_DEG2 && is_zero(ES->poly[0])) ES->poly[0] = nq(1, 1);
        ES->screen = 1;
      }
    } else if (ES->screen == 1) {
      if (e == K_BACK) ES->screen = 0;
      else data_key(e);
    } else {
      if (e == K_UP) { if (ES->rsel > 0) ES->rsel--; }
      else if (e == K_DOWN) ES->rsel++;
      else if (e == K_BACK || e == K_OK || e == K_EXE || e == K_LEFT) ES->screen = 1;
    }
    redraw();
  }
}
