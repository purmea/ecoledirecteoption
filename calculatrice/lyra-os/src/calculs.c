// Lyra pour NumWorks : application Calculs (historique, résultats exacts et décimaux).
#include "compat.h"
#include "work.h"
#include <stdio.h>
#include <string.h>

#include "editor.h"
#include "layout.h"
#include "lyra.h"
#include <math.h>

#define HMAX 24
#define TOP SB_H
#define INPUT_Y (SCR_H - 30)
#define HIST_H (INPUT_Y - 1 - TOP)

typedef struct {
  char in[ED_MAX + 1];
  num_t res;
  bool cx;      // résultat complexe (re + i·im) : res n'est pas utilisé
  cx_t z;
} entry_t;

// État gardé quand on quitte l'application (dans g_app)
typedef struct {
  entry_t h[HMAX];
  int hn;
  editor_t ed;
  num_t ans;
  bool ans_set;
  bool ans_cx;
  cx_t ans_z;
} calc_state_t;
#define CS ((calc_state_t *)g_app.c)
#define H (CS->h)
#define hn (CS->hn)
#define ED (CS->ed)
#define ANS (CS->ans)
#define ans_set (CS->ans_set)
// Couleurs de l'historique : sélection bleutée et filet entre les calculs
#define C_HSEL RGB(0xdc, 0xe5, 0xf2)
#define C_HSEP RGB(0xcd, 0xd5, 0xe0)
static int sel = -1, part = 0;  // part 0 = résultat, 1 = saisie
static int bottom = -1;         // entrée affichée tout en bas


static void arena_reset(arena_t *a) {
  a->buf = g_work.c;
  a->size = WORK_SIZE;
  a->used = 0;
}

// Le développement décimal est-il exact (dénominateur 2^a·5^b) ?
static bool decimal_exact(num_t v) {
  if (v.k != NK_Q) return false;
  int64_t d = v.d;
  while (d % 2 == 0) d /= 2;
  while (d % 5 == 0) d /= 5;
  if (d != 1) return false;
  char b[48];
  return fmt_double(ntod(v), b, 10) && strchr(b, 0xE1) == NULL;
}

// Nombre complexe écrit en ligne : « a+bi » ou « r·e^(θi) » selon les Paramètres
static void cx_text(cx_t z, char *out, int max) {
  char a[40], b[40];
  if (g_settings.complex == CPLX_EXP && z.im != 0) {
    double r = hypot(z.re, z.im), t = atan2(z.im, z.re);
    fmt_result(t, b);
    if (fabs(r - 1) < 1e-14) snprintf(out, max, "e^(%si)", b);
    else {
      fmt_result(r, a);
      snprintf(out, max, "%se^(%si)", a, b);
    }
    return;
  }
  fmt_result(fabs(z.im), b);
  const char *coef = strcmp(b, "1") == 0 ? "" : b;
  if (z.im == 0) fmt_result(z.re, out);
  else if (z.re == 0) snprintf(out, max, "%s%si", z.im < 0 ? "-" : "", coef);
  else {
    fmt_result(z.re, a);
    snprintf(out, max, "%s%s%si", a, z.im < 0 ? "-" : "+", coef);
  }
}

// Texte affiché tel quel (en ligne) ou mis en forme en 2D (écriture naturelle)
static dnode_t *lay_src(const char *src, arena_t *ar) {
  if (!g_settings.linear) {
    node_t *n = parse(src, ar);
    if (n) return lay_expr(n, ar);
  }
  char *c = arena_alloc(ar, strlen(src) + 1);
  if (!c) return lay_text("?", ar);
  strcpy(c, src);
  return lay_text(c, ar);
}

static dnode_t *result_layout(const entry_t *e, arena_t *ar) {
  num_t v = e->res;
  if (e->cx) {
    char b[96];
    cx_text(e->z, b, sizeof b);
    return lay_src(b, ar);
  }
  if (v.k == NK_ERR) return lay_num(v, ar);
  if (v.k == NK_D) {
    char b[48];
    fmt_result(v.v, b);
    return lay_src(b, ar);
  }
  dnode_t *ex;
  if (g_settings.linear) {
    char b[96];
    num_linear(v, b, sizeof b);
    ex = lay_src(b, ar);
  } else {
    ex = lay_num(v, ar);
  }
  char *b = arena_alloc(ar, 48);
  if (!b) return ex;
  fmt_result(ntod(v), b);
  // entier en écriture décimale : rien à ajouter
  if (v.k == NK_Q && v.d == 1 && g_settings.display == DISP_DEC && !strchr(b, 0xE1)) return ex;
  dnode_t *r = lay_row2(ex, lay_text(decimal_exact(v) || (v.k == NK_Q && v.d == 1) ? " = " : " \xe2\x89\x88 ", ar), ar);
  return lay_row2(r, lay_text(b, ar), ar);
}

typedef struct { dnode_t *in, *out; int hin, hout; } built_t;

static built_t build(int i, arena_t *ar) {
  built_t b;
  b.in = lay_src(H[i].in, ar);
  b.out = result_layout(&H[i], ar);
  lay_measure(b.in, false);
  lay_measure(b.out, false);
  b.hin = b.in->h + 8;
  b.hout = b.out->h + 8;
  return b;
}

static void draw_history(void) {
  ui_clip(0, TOP, SCR_W, HIST_H);
  fill(0, TOP, SCR_W, HIST_H, C_WHITE);
  if (hn == 0) {
    ui_noclip();
    return;
  }
  if (sel < 0) bottom = hn - 1;
  else {
    if (sel > bottom) bottom = sel;
    // L'entrée choisie doit tenir entièrement à l'écran
    int h = 0;
    arena_t ar;
    for (int i = bottom; i >= sel; i--) {
      arena_reset(&ar);
      built_t b = build(i, &ar);
      h += b.hin + b.hout + 1;
    }
    if (h > HIST_H) bottom = sel;
  }
  int yb = TOP + HIST_H;
  for (int i = bottom; i >= 0 && yb > TOP; i--) {
    arena_t ar;
    arena_reset(&ar);
    built_t b = build(i, &ar);
    bool sOut = sel == i && part == 0, sIn = sel == i && part == 1;
    // Résultat (aligné à droite)
    int y = yb - b.hout;
    color_t bg = sOut ? C_HSEL : C_WHITE;
    fill(0, y, SCR_W, b.hout, bg);
    int x = SCR_W - 8 - b.out->w;
    if (x < 6) x = 6;
    lay_draw(b.out, x, y + 4, false, !H[i].cx && H[i].res.k == NK_ERR ? C_CORAL : C_INK, bg);
    // Saisie (alignée à gauche)
    y -= b.hin;
    bg = sIn ? C_HSEL : C_WHITE;
    fill(0, y, SCR_W, b.hin, bg);
    lay_draw(b.in, 6, y + 4, false, C_INK, bg);
    y -= 1;
    fill(0, y, SCR_W, 1, C_HSEP);
    yb = y;
  }
  ui_noclip();
}

static void draw_input(bool caret) {
  fill(0, INPUT_Y - 1, SCR_W, 1, C_HSEP);
  fill(0, INPUT_Y, SCR_W, SCR_H - INPUT_Y, C_WHITE);
  ed_draw(&ED, 6, INPUT_Y + 6, SCR_W - 12, NULL, caret && sel < 0, C_WHITE);
}

static void draw_all(bool caret) {
  status_bar("CALCULS");
  draw_history();
  draw_input(caret);
}

static void push(const char *in, num_t r, bool cx, cx_t z) {
  if (hn == HMAX) {
    memmove(H, H + 1, sizeof(entry_t) * (HMAX - 1));
    hn--;
  }
  strncpy(H[hn].in, in, ED_MAX);
  H[hn].in[ED_MAX] = 0;
  H[hn].res = r;
  H[hn].cx = cx;
  H[hn].z = z;
  hn++;
}

static bool compute(const char *src) {
  arena_t ar;
  arena_reset(&ar);
  node_t *n = parse(src, &ar);
  if (!n) {
    draw_all(true);
    toast("Erreur de syntaxe");
    return false;
  }
  // ans complexe : seul le calcul complexe peut s'en servir
  num_t r = eval_exact(n, !ans_set ? nq(0, 1) : CS->ans_cx ? nerr(ERR_NONREAL) : ANS, g_settings.angle);
  if (r.k == NK_ERR && r.err == ERR_X) {
    draw_all(true);
    toast("x n'a pas de valeur ici");
    return false;
  }
  /* Nombres complexes : quand la saisie contient i, ou quand le résultat
   * n'est pas réel et que la forme complexe est choisie dans les Paramètres */
  cx_t z = {0, 0};
  bool cx = false;
  if (r.k == NK_ERR && r.err == ERR_NONREAL && (uses_i(n) || g_settings.complex != CPLX_REAL || CS->ans_cx)) {
    cx_t a = !ans_set ? (cx_t){0, 0} : CS->ans_cx ? CS->ans_z : (cx_t){ntod(ANS), 0};
    if (eval_cx(n, a, g_settings.angle, &z)) {
      if (z.im == 0) r = nd(z.re);
      else cx = true;
    } else {
      r = nerr(ERR_UNDEF);
    }
  }
  push(src, r, cx, z);
  if (cx) {
    ans_set = true;
    CS->ans_cx = true;
    CS->ans_z = z;
  } else if (r.k != NK_ERR) {
    ANS = r;
    ans_set = true;
    CS->ans_cx = false;
  }
  return true;
}

typedef struct { const char *label, *ins; } tool_t;
static const tool_t TOOLS[] = {
    {"abs(x)      valeur absolue", "abs("},
    {"root(x,n)   racine n-ie" "\xcc\x80" "me", "root("},
    {"x!          factorielle", "!"},
    {"floor(x)    partie entie" "\xcc\x80" "re", "floor("},
    {"ceil(x)     arrondi supe" "\xcc\x81" "rieur", "ceil("},
    {"round(x,n)  arrondi", "round("},
    {"binomial(n,k)  combinaisons", "binomial("},
    {"permute(n,k)   arrangements", "permute("},
    {"gcd(a,b)    PGCD", "gcd("},
    {"lcm(a,b)    PPCM", "lcm("},
    {"log(x,b)    logarithme de base b", "log("},
    {"sinh(x)", "sinh("},
    {"cosh(x)", "cosh("},
    {"tanh(x)", "tanh("},
    {"e           constante d'Euler", "e"},
    {"i           nombre imaginaire", "i"},
    {"re(z)       partie re" "\xcc\x81" "elle", "re("},
    {"im(z)       partie imaginaire", "im("},
    {"arg(z)      argument", "arg("},
    {"conj(z)     conjugue" "\xcc\x81", "conj("},
};

static void toolbox(void) {
  const char *items[sizeof(TOOLS) / sizeof(TOOLS[0])];
  int n = sizeof(TOOLS) / sizeof(TOOLS[0]);
  for (int i = 0; i < n; i++) items[i] = TOOLS[i].label;
  int c = menu("Outils", items, n, 0);
  if (c >= 0) ed_insert(&ED, TOOLS[c].ins);
}

void app_calculs(void) {
  _Static_assert(sizeof(calc_state_t) <= APP_SIZE, "g_app trop petit");
  app_load("calculs", sizeof(calc_state_t));
  sel = -1;
  part = 0;
  bottom = -1;
  bool caret = true;
  draw_all(caret);
  for (;;) {
    ev_t ev = next_event(500);
    if (ev == EV_NONE) {
      caret = !caret;
      if (sel < 0) draw_input(caret);
      continue;
    }
    caret = true;
    if (ev == K_SHIFT || ev == K_ALPHA || ev == K_ALPHA_LOCK) {
      status_bar("CALCULS");
      continue;
    }
    if (sel >= 0) {
      if (ev == K_UP) {
        if (part == 0) part = 1;
        else if (sel > 0) { sel--; part = 0; }
      } else if (ev == K_DOWN) {
        if (part == 1) part = 0;
        else if (sel < hn - 1) { sel++; part = 1; }
        else sel = -1;
      } else if (ev == K_OK || ev == K_EXE) {
        if (part == 1) ed_insert(&ED, H[sel].in);
        else if (H[sel].cx) {
          char b[96];
          cx_text(H[sel].z, b, sizeof b);
          ed_insert(&ED, b);
        } else if (H[sel].res.k != NK_ERR) {
          char b[96];
          num_linear(H[sel].res, b, sizeof b);
          ed_insert(&ED, b);
        }
        sel = -1;
      } else if (ev == K_BACKSPACE) {
        memmove(H + sel, H + sel + 1, sizeof(entry_t) * (hn - sel - 1));
        hn--;
        if (sel >= hn) sel = hn - 1;
        part = 0;
      } else if (ev == K_CLEAR) {
        hn = 0;
        sel = -1;
      } else if (ev == K_BACK) {
        sel = -1;
      } else if (ed_key(&ED, ev)) {
        sel = -1;
      }
      draw_all(caret);
      continue;
    }
    switch (ev) {
      case K_EXE:
      case K_OK:
        if (ED.len == 0) {
          if (hn > 0 && compute(H[hn - 1].in)) draw_all(caret);
        } else if (compute(ED.buf)) {
          ed_clear(&ED);
          draw_all(caret);
        }
        break;
      case K_UP:
        if (hn > 0) {
          sel = hn - 1;
          part = 0;
          draw_all(caret);
        }
        break;
      case K_BACK:
        return;
      case K_CLEAR:
        if (ED.len == 0) hn = 0;
        ed_clear(&ED);
        draw_all(caret);
        break;
      case K_TOOLBOX:
        toolbox();
        draw_all(caret);
        break;
      case K_VAR:
        if (ans_set) ed_insert(&ED, "ans");
        draw_input(caret);
        break;
      default:
        if (ed_key(&ED, ev)) draw_input(caret);
    }
  }
}
