// Lyra : application Suites (suites explicites ou récurrentes, graphique, tableau de valeurs).
#include "compat.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "editor.h"
#include "expr.h"
#include "layout.h"
#include "lyra.h"
#include "widgets.h"
#include "work.h"

#define NSEQ 3
#define WIN 256  // termes récurrents gardés en mémoire (fenêtre glissante)

typedef struct {
  char ex[NSEQ][ED_MAX + 1];
  bool on[NSEQ];
  int8_t type[NSEQ];  // 0 : u(n) = f(n) ; 1 : u(n+1) = f(n, u(n)) ; 2 : u(n+2) = f(n, u(n), u(n+1))
  int8_t n0[NSEQ];    // premier rang : 0 ou 1
  double init[NSEQ][2];
  int tab;
  bool on_tabs;
  int lsel, ltop;
  int cs, cn;    // graphique : suite et rang du curseur
  bool gman;     // rangs affichés réglés à la main
  int gn0, gn1;  // rangs affichés
  int tstart, trow;
} seq_state_t;
#define QS ((seq_state_t *)g_app.c)
#define WINV(s, m) (((double *)APP_FREE(sizeof(seq_state_t)))[(s) * WIN + (m) % WIN])

static const char SNAME[NSEQ] = {'u', 'v', 'w'};
static const color_t SCOL[NSEQ] = {C_CORAL, C_INDIGO, RGB(0x0d, 0x9c, 0x8c)};
static const char *const TABS[] = {"Suites", "Graphique", "Tableau"};

static void redraw(void);
static void title(void) { status_bar("SUITES"); }

/* ---------- calcul des termes ---------- */

static node_t *SN[NSEQ];
static bool s_bad[NSEQ];
static size_t s_used;  // place prise dans g_work par les définitions analysées

/* Les termes des suites récurrentes sont calculés rang après rang, toutes les
 * suites ensemble (elles peuvent se citer l'une l'autre) ; on garde les WIN
 * derniers rangs. s_fp : rang en cours de calcul, s_st : état de chaque suite
 * à ce rang (0 à faire, 1 en cours, 2 fait). */
static int s_wb, s_fp, s_depth;
static int8_t s_st[NSEQ];
static bool s_busy;

static void reset(void) {
  s_wb = s_fp = 0;
  memset(s_st, 0, sizeof s_st);
}

static double front(int s) {
  int m = s_fp;
  if (s_st[s] == 2) return WINV(s, m);
  if (s_st[s] == 1) return NAN;  // la suite se cite elle-même au même rang
  s_st[s] = 1;
  bool was = s_busy;
  s_busy = true;
  int k = m - QS->n0[s], t = QS->type[s];
  double r = k < 0 ? NAN : k < t ? QS->init[s][k] : eval_d(SN[s], m - t, 0, g_settings.angle);
  s_busy = was;
  WINV(s, m) = r;
  s_st[s] = 2;
  return r;
}

static void advance(void) {
  for (int s = 0; s < NSEQ; s++)
    if (SN[s] && QS->type[s] > 0) front(s);
  s_fp++;
  if (s_fp - s_wb >= WIN) s_wb = s_fp - WIN + 1;
  memset(s_st, 0, sizeof s_st);
}

static double term(int s, double mv) {
  if (s < 0 || s >= NSEQ || !SN[s] || !isfinite(mv)) return NAN;
  if (mv != floor(mv) || mv < 0 || mv > 1e7) return NAN;
  int m = (int)mv;
  if (m < QS->n0[s]) return NAN;
  if (QS->type[s] == 0) {
    if (s_depth >= 12) return NAN;  // définitions qui se citent sans fin
    s_depth++;
    double r = eval_d(SN[s], m, 0, g_settings.angle);
    s_depth--;
    return r;
  }
  if (m >= s_wb && m < s_fp) return WINV(s, m);
  if (m == s_fp) return front(s);
  if (s_busy) return NAN;  // rang futur pendant un calcul
  if (m < s_wb) reset();
  if (m - s_fp > 2000000) return NAN;
  while (s_fp < m) advance();
  return front(s);
}

static void compile(void) {
  arena_t ar = {g_work.c, WORK_SIZE, 0};
  g_expr_seq = true;
  g_seq_eval = term;
  for (int s = 0; s < NSEQ; s++) {
    SN[s] = NULL;
    s_bad[s] = false;
    if (QS->on[s] && QS->ex[s][0]) {
      SN[s] = parse(QS->ex[s], &ar);
      s_bad[s] = !SN[s];
    }
  }
  s_used = ar.used;
  reset();
}

static int count_on(void) {
  int n = 0;
  for (int s = 0; s < NSEQ; s++) n += QS->on[s];
  return n;
}

static void def_prefix(int s, char *b) {
  static const char *const T[] = {"(n)=", "(n+1)=", "(n+2)="};
  snprintf(b, 12, "%c%s", SNAME[s], T[QS->type[s]]);
}

static void init_prefix(int s, int k, char *b) { snprintf(b, 16, "%c(%d)=", SNAME[s], QS->n0[s] + k); }

/* ---------- liste des suites ---------- */

typedef struct {
  int8_t s, k;  // k = 0 : définition ; 1, 2 : terme initial ; s = -1 : « ajouter »
} lrow_t;

static int list_rows(lrow_t *r) {
  int n = 0;
  for (int s = 0; s < NSEQ; s++) {
    if (!QS->on[s]) continue;
    r[n++] = (lrow_t){s, 0};
    for (int k = 0; k < QS->type[s]; k++) r[n++] = (lrow_t){s, k + 1};
  }
  if (count_on() < NSEQ) r[n++] = (lrow_t){-1, -1};
  return n;
}

static dnode_t *def_layout(int s, arena_t *ar, bool *small) {
  dnode_t *d = SN[s] ? lay_expr(SN[s], ar) : lay_text(QS->ex[s][0] ? QS->ex[s] : "", ar);
  lay_measure(d, false);
  *small = d->h > 26;
  if (*small) lay_measure(d, true);
  return d;
}

static void draw_list(void) {
  lrow_t r[NSEQ * 3 + 1];
  int n = list_rows(r);
  if (QS->lsel >= n) QS->lsel = n - 1;
  if (QS->lsel < 0) QS->lsel = 0;
  int rh[NSEQ * 3 + 1];
  for (int i = 0; i < n; i++) {
    rh[i] = r[i].k > 0 ? 26 : 32;
    if (r[i].k == 0) {
      arena_t ar = {g_work.c + s_used, WORK_SIZE - s_used, 0};
      bool small;
      dnode_t *d = def_layout(r[i].s, &ar, &small);
      if (d->h + 10 > rh[i]) rh[i] = d->h + 10;
    }
  }
  ui_clip(0, CY, SCR_W, SCR_H - CY);
  fill(0, CY, SCR_W, SCR_H - CY, C_BG2);
  int top = CY + 6, bottom = SCR_H - 24;
  if (QS->lsel < QS->ltop) QS->ltop = QS->lsel;
  for (;;) {
    int h = 0;
    for (int k = QS->ltop; k <= QS->lsel; k++) h += rh[k];
    if (h <= bottom - top || QS->ltop >= QS->lsel) break;
    QS->ltop++;
  }
  int total = 0;
  for (int i = QS->ltop; i < n; i++) total += rh[i];
  if (total > bottom - top) total = bottom - top;
  fill_round(6, top - 1, SCR_W - 12, total + 2, 6, C_LINE);
  ui_clip(0, top, SCR_W, bottom - top + 1);
  int y = top;
  for (int i = QS->ltop; i < n && y < bottom; y += rh[i], i++) {
    bool sel = !QS->on_tabs && QS->lsel == i;
    color_t bg = sel ? C_ACC_L : C_WHITE;
    fill(7, y, SCR_W - 14, rh[i] - 1, bg);
    if (sel) fill(7, y, 3, rh[i] - 1, C_ACC);
    int s = r[i].s, cy = y + (rh[i] - 1) / 2;
    char name[16];
    if (s < 0) {
      text("+ Ajouter une suite", 16, y + 8, false, C_MUTED, bg);
    } else if (r[i].k == 0) {
      fill_round(14, cy - 4, 8, 8, 3, SCOL[s]);
      def_prefix(s, name);
      text(name, 28, cy - 9, true, SCOL[s], bg);
      int x = 28 + text_w(name, true) + 4;
      arena_t ar = {g_work.c + s_used, WORK_SIZE - s_used, 0};
      bool small;
      dnode_t *d = def_layout(s, &ar, &small);
      ui_clip(x, y, SCR_W - 10 - x, rh[i] - 1);
      if (QS->ex[s][0]) lay_draw(d, x, y + (rh[i] - 1 - d->h) / 2, small, s_bad[s] ? C_CORAL : C_INK, bg);
      else text("vide", x, cy - 7, false, C_MUTED, bg);
      ui_clip(0, top, SCR_W, bottom - top + 1);
    } else {
      init_prefix(s, r[i].k - 1, name);
      text(name, 44, cy - 9, true, SCOL[s], bg);
      double v = QS->init[s][r[i].k - 1];
      char b[32];
      if (isfinite(v)) fmt_num(v, b, 10);
      else strcpy(b, A_GRAVE " d" E_AIGU "finir");
      text(b, 44 + text_w(name, true) + 4, cy - 9, isfinite(v), isfinite(v) ? C_INK : C_MUTED, bg);
    }
  }
  ui_clip(0, CY, SCR_W, SCR_H - CY);
  text("OK : modifier   outils : options", 10, SCR_H - 18, false, C_MUTED, C_BG2);
  ui_noclip();
}

#define NTB 12
static const char *const TB_ITEMS[NTB] = {"n", "u(n)", "u(n+1)", "v(n)", "v(n+1)", "w(n)", "w(n+1)",
                                          "abs(x)", "floor(x)", "round(x,n)", "binomial(n,k)", "x!"};
static const char *const TB_INS[NTB] = {"n", "u(n)", "u(n+1)", "v(n)", "v(n+1)", "w(n)", "w(n+1)",
                                        "abs(", "floor(", "round(", "binomial(", "!"};

static bool edit_def(int s) {
  char buf[ED_MAX + 1], pre[12];
  strcpy(buf, QS->ex[s]);
  def_prefix(s, pre);
  for (;;) {
    g_expr_seq = true;
    if (!edit_bottom_ex(pre, buf, sizeof buf, redraw, TB_ITEMS, TB_INS, NTB)) return false;
    if (!buf[0]) { redraw(); return false; }
    arena_t ar = {g_work.c + s_used, WORK_SIZE - s_used, 0};
    if (parse(buf, &ar)) break;
    message("Erreur de syntaxe");
    redraw();
  }
  strcpy(QS->ex[s], buf);
  compile();
  return true;
}

static void edit_init(int s, int k) {
  char label[16];
  init_prefix(s, k, label);
  double v = QS->init[s][k];
  g_expr_seq = false;
  g_seq_eval = NULL;
  if (input_number("Terme initial", label, &v)) QS->init[s][k] = v;
  g_expr_seq = true;
  g_seq_eval = term;
  reset();
}

static int choose_type(int s, int cur) {
  char a[40], b[40], c[40];
  snprintf(a, sizeof a, "Explicite : %c(n)", SNAME[s]);
  snprintf(b, sizeof b, "R" E_AIGU "currente : %c(n+1)", SNAME[s]);
  snprintf(c, sizeof c, "R" E_AIGU "currente d'ordre 2 : %c(n+2)", SNAME[s]);
  const char *const items[] = {a, b, c};
  return menu("Type de suite", items, 3, cur);
}

static void select_row(int s, int k) {
  lrow_t r[NSEQ * 3 + 1];
  int n = list_rows(r);
  for (int i = 0; i < n; i++)
    if (r[i].s == s && r[i].k == k) QS->lsel = i;
}

static void add_seq(void) {
  int s = 0;
  while (s < NSEQ && QS->on[s]) s++;
  if (s == NSEQ) return;
  int t = choose_type(s, 1);
  if (t < 0) { redraw(); return; }
  QS->on[s] = true;
  QS->type[s] = t;
  QS->n0[s] = 0;
  QS->ex[s][0] = 0;
  QS->init[s][0] = QS->init[s][1] = NAN;
  compile();
  select_row(s, 0);
  redraw();
  if (!edit_def(s)) {
    QS->on[s] = false;
    compile();
    return;
  }
  for (int k = 0; k < t; k++) {
    select_row(s, k + 1);
    redraw();
    edit_init(s, k);
  }
  select_row(s, 0);
  QS->gman = false;
  if (count_on() == 1) QS->cs = s;
}

static void seq_options(int s) {
  char a[40];
  snprintf(a, sizeof a, "Premier rang : %d", QS->n0[s] ? 0 : 1);
  const char *const items[] = {"Type de suite", a, "Supprimer la suite"};
  int c = menu("Options", items, 3, 0);
  if (c == 0) {
    int t = choose_type(s, QS->type[s]);
    if (t >= 0 && t != QS->type[s]) {
      QS->type[s] = t;
      compile();
    }
  } else if (c == 1) {
    QS->n0[s] = !QS->n0[s];
    compile();
  } else if (c == 2) {
    QS->on[s] = false;
    QS->ex[s][0] = 0;
    compile();
  }
  QS->gman = false;
}

static void list_key(ev_t e) {
  lrow_t r[NSEQ * 3 + 1];
  int n = list_rows(r);
  if (e == K_UP && QS->lsel == 0) { QS->on_tabs = true; return; }
  if (list_nav(e, n, &QS->lsel)) return;
  if (e == K_BACK) { QS->on_tabs = true; return; }
  lrow_t cur = r[QS->lsel];
  if (cur.s < 0) {
    if (e == K_OK || e == K_EXE) add_seq();
    return;
  }
  if (e == K_TOOLBOX) { seq_options(cur.s); return; }
  if (cur.k == 0) {
    if (e == K_OK || e == K_EXE) edit_def(cur.s);
    else if (e == K_BACKSPACE) {
      QS->on[cur.s] = false;
      QS->ex[cur.s][0] = 0;
      compile();
    }
  } else if (e == K_OK || e == K_EXE) {
    edit_init(cur.s, cur.k - 1);
  }
}

/* ---------- graphique ---------- */

#define GY1 (SCR_H - 20)

static bool defined(int s) { return s >= 0 && s < NSEQ && QS->on[s] && SN[s]; }

static int first_defined(int from, int dir) {
  for (int k = 0; k < NSEQ; k++) {
    int s = ((from + dir * k) % NSEQ + NSEQ) % NSEQ;
    if (defined(s)) return s;
  }
  return -1;
}

static int min_rank(void) {
  int m = 1;
  for (int s = 0; s < NSEQ; s++)
    if (defined(s) && QS->n0[s] < m) m = QS->n0[s];
  return m;
}

static void window(plot_t *pl) {
  if (!QS->gman || QS->gn1 <= QS->gn0) {
    QS->gn0 = min_rank();
    QS->gn1 = QS->gn0 + 30;
  }
  int span = QS->gn1 - QS->gn0, step = span > 600 ? span / 300 : 1;
  double lo = INFINITY, hi = -INFINITY;
  for (int s = 0; s < NSEQ; s++) {
    if (!defined(s)) continue;
    for (int n = QS->gn0; n <= QS->gn1; n += step) {
      double v = term(s, n);
      if (!isfinite(v) || fabs(v) > 1e15) continue;
      if (v < lo) lo = v;
      if (v > hi) hi = v;
    }
  }
  if (!(lo <= hi)) { lo = -1; hi = 1; }
  if (lo > 0 && lo < (hi - lo) * 0.5) lo = 0;  // garder l'axe des abscisses si c'est proche
  if (hi < 0 && -hi < (hi - lo) * 0.5) hi = 0;
  double m = span * 0.06 + 0.5;
  pl->xmin = QS->gn0 - m;
  pl->xmax = QS->gn1 + m;
  pl_fit(lo, hi, 0.15, &pl->ymin, &pl->ymax);
  pl->y0 = CY;
  pl->y1 = GY1;
}

static void empty_note(void) {
  fill(0, CY, SCR_W, SCR_H - CY, C_WHITE);
  text_center("Aucune suite", SCR_W / 2, CY + 80, true, C_MUTED, C_WHITE);
  text_center("D" E_AIGU "finissez une suite dans l'onglet Suites", SCR_W / 2, CY + 104, false, C_MUTED, C_WHITE);
}

static void draw_graph(void) {
  if (!defined(QS->cs)) QS->cs = first_defined(0, 1);
  if (QS->cs < 0) { empty_note(); return; }
  if (QS->cn < QS->n0[QS->cs]) QS->cn = QS->n0[QS->cs];
  plot_t pl;
  window(&pl);
  pl_frame(&pl, true);
  ui_clip(0, pl.y0, SCR_W, pl.y1 - pl.y0);
  int span = QS->gn1 - QS->gn0, step = span > 600 ? span / 300 : 1;
  for (int s = 0; s < NSEQ; s++) {
    if (!defined(s)) continue;
    for (int n = QS->gn0; n <= QS->gn1; n += step) {
      double v = term(s, n);
      if (!isfinite(v)) continue;
      pl_dot(pl_x(&pl, n), pl_y(&pl, v), span > 120 ? 1 : 2, SCOL[s]);
    }
  }
  int s = QS->cs, n = QS->cn;
  double v = term(s, n);
  if (!QS->on_tabs) {
    int x = pl_x(&pl, n);
    for (int yy = pl.y0; yy < pl.y1; yy += 4) fill(x, yy, 1, 2, C_AXIS);
    if (isfinite(v)) {
      int y = pl_y(&pl, v);
      pl_dot(x, y, 4, SCOL[s]);
      pl_dot(x, y, 2, C_WHITE);
    }
  }
  ui_noclip();
  char l[64], vb[32];
  fmt_num(v, vb, 9);
  snprintf(l, sizeof l, "n=%d   %c(%d)=%s", n, SNAME[s], n, vb);
  pl_banner(GY1, l, NULL, SCOL[s]);
}

static void follow(void) {
  int w = QS->gn1 - QS->gn0;
  if (QS->cn < QS->gn0) { QS->gman = true; QS->gn0 = QS->cn; QS->gn1 = QS->cn + w; }
  if (QS->cn > QS->gn1) { QS->gman = true; QS->gn1 = QS->cn; QS->gn0 = QS->cn - w; }
  if (QS->gn0 < 0) { QS->gn1 -= QS->gn0; QS->gn0 = 0; }
}

static void sum_terms(void) {
  int s = QS->cs, a = QS->n0[s], b = QS->cn;
  if (!input_int("Somme des termes", "de n=", &a, QS->n0[s], 10000000)) return;
  if (b < a) b = a;
  if (!input_int("Somme des termes", A_GRAVE " n=", &b, a, 10000000)) return;
  if (b - a > 1000000) { message("Trop de termes"); return; }
  double sum = 0;
  for (int k = a; k <= b; k++) sum += term(s, k);
  char vb[32], body[128];
  fmt_num(sum, vb, 10);
  snprintf(body, sizeof body, "\xce\xa3 %c(k) pour k de %d " A_GRAVE " %d\n= %s", SNAME[s], a, b, vb);
  info_box("Somme des termes", body);
}

static void graph_menu(void) {
  static const char *const items[] = {"Ajustement automatique", "Rangs affich" E_AIGU "s", "Aller au rang n = ...",
                                      "Somme des termes"};
  int c = menu("Graphique", items, 4, 0);
  redraw();
  if (c == 0) QS->gman = false;
  else if (c == 1) {
    int a = QS->gn0, b = QS->gn1;
    if (!input_int("Rangs affich" E_AIGU "s", "de n=", &a, 0, 10000000)) return;
    if (b <= a) b = a + 30;
    if (!input_int("Rangs affich" E_AIGU "s", A_GRAVE " n=", &b, a + 1, 10000000)) return;
    QS->gman = true;
    QS->gn0 = a;
    QS->gn1 = b;
    if (QS->cn < a || QS->cn > b) QS->cn = a;
  } else if (c == 2) {
    int n = QS->cn;
    if (input_int("Aller au rang", "n=", &n, QS->n0[QS->cs], 10000000)) {
      QS->cn = n;
      follow();
    }
  } else if (c == 3) sum_terms();
}

static void graph_key(ev_t e) {
  if (QS->cs < 0) {
    if (e == K_UP || e == K_BACK) QS->on_tabs = true;
    return;
  }
  int s = QS->cs;
  if (e == K_LEFT && QS->cn > QS->n0[s]) QS->cn--;
  else if (e == K_RIGHT && QS->cn < 10000000) QS->cn++;
  else if (e == K_DOWN) QS->cs = first_defined(s + 1, 1);
  else if (e == K_UP) {
    int p = first_defined(s - 1, -1);
    if (p >= s || p < 0) QS->on_tabs = true;
    else QS->cs = p;
  } else if (e == K_PLUS || e == K_MINUS) {
    int w = QS->gn1 - QS->gn0;
    w = e == K_PLUS ? w / 2 : w * 2;
    if (w < 4) w = 4;
    if (w > 10000000) w = 10000000;
    QS->gman = true;
    QS->gn0 = QS->cn - w / 2;
    if (QS->gn0 < 0) QS->gn0 = 0;
    QS->gn1 = QS->gn0 + w;
  } else if (e == K_OK || e == K_EXE || e == K_TOOLBOX) graph_menu();
  else if (e == K_BACK) QS->on_tabs = true;
  follow();
}

/* ---------- tableau ---------- */

#define TROWS 8

static void draw_table(void) {
  int idx[NSEQ], nc = 0;
  for (int s = 0; s < NSEQ; s++)
    if (defined(s)) idx[nc++] = s;
  ui_clip(0, CY, SCR_W, SCR_H - CY);
  fill(0, CY, SCR_W, SCR_H - CY, C_WHITE);
  if (!nc) { empty_note(); ui_noclip(); return; }
  int cols = 1 + nc, cw = SCR_W / cols, y = CY;
  fill(0, y, SCR_W, 22, C_BG2);
  text_center("n", cw / 2, y + 2, true, C_INK, C_BG2);
  char b[32];
  for (int i = 0; i < nc; i++) {
    snprintf(b, sizeof b, "%c(n)", SNAME[idx[i]]);
    text_center(b, cw * (i + 1) + cw / 2, y + 4, false, SCOL[idx[i]], C_BG2);
  }
  fill(0, y + 22, SCR_W, 1, C_LINE);
  y += 23;
  for (int r = 0; r < TROWS; r++, y += 22) {
    int n = QS->tstart + r;
    bool sel = !QS->on_tabs && r == QS->trow;
    color_t bg = sel ? C_ACC_L : (r & 1 ? C_ACC_LL : C_WHITE);
    fill(0, y, SCR_W, 22, bg);
    snprintf(b, sizeof b, "%d", n);
    text_right(b, cw - 4, y + 4, false, C_INK, bg);
    for (int c = 0; c < nc; c++) {
      double v = term(idx[c], n);
      if (n < QS->n0[idx[c]]) strcpy(b, "");
      else fmt_fit(v, b, cw - 6);
      text_right(b, cw * (c + 2) - 4, y + 4, false, C_INK, bg);
      fill(cw * (c + 1), y, 1, 22, C_LINE);
    }
  }
  ui_noclip();
}

static void table_key(ev_t e) {
  if (e == K_DOWN) {
    if (QS->trow < TROWS - 1) QS->trow++;
    else if (QS->tstart < 10000000) QS->tstart++;
  } else if (e == K_UP) {
    if (QS->trow > 0) QS->trow--;
    else if (QS->tstart > 0) QS->tstart--;
    else QS->on_tabs = true;
  } else if (e == K_OK || e == K_EXE || e == K_TOOLBOX) {
    static const char *const items[] = {"Aller au rang n = ..."};
    int c = menu("Tableau", items, 1, 0);
    redraw();
    int n = QS->tstart + QS->trow;
    if (c == 0 && input_int("Aller au rang", "n=", &n, 0, 10000000)) {
      QS->tstart = n;
      QS->trow = 0;
    }
  } else if (e == K_BACK) QS->on_tabs = true;
}

/* ---------- application ---------- */

static void redraw(void) {
  title();
  tabs(TABS, 3, QS->tab, QS->on_tabs);
  if (QS->tab == 0) draw_list();
  else if (QS->tab == 1) draw_graph();
  else draw_table();
}

void app_suites(void) {
  if (!app_load("suites", sizeof(seq_state_t))) {
    QS->on_tabs = false;
    QS->cs = 0;
  }
  compile();
  redraw();
  for (;;) {
    ev_t e = next_event(-1);
    if (e == K_SHIFT || e == K_ALPHA || e == K_ALPHA_LOCK) { title(); continue; }
    if (QS->on_tabs) {
      if (e == K_LEFT && QS->tab > 0) QS->tab--;
      else if (e == K_RIGHT && QS->tab < 2) QS->tab++;
      else if (e == K_DOWN || e == K_OK || e == K_EXE) QS->on_tabs = false;
      else if (e == K_BACK) return;
      redraw();
      continue;
    }
    if (QS->tab == 0) list_key(e);
    else if (QS->tab == 1) graph_key(e);
    else table_key(e);
    redraw();
  }
}
