// Lyra pour NumWorks : application Calculs (historique, résultats exacts et décimaux).
#include "compat.h"
#include "work.h"
#include <stdio.h>
#include <string.h>

#include "editor.h"
#include "layout.h"
#include "lyra.h"
#include "valeur.h"
#include <math.h>

#define HMAX 16
#define TOP SB_H
#define INPUT_Y (SCR_H - 30)
#define HIST_H (INPUT_Y - 1 - TOP)

typedef struct {
  char in[ED_MAX + 1];
  char out[OUT_MAX];  // résultat exact (ou décimal)
  char alt[ALT_MAX];  // valeur décimale affichée après « = » ou « ≈ »
  int8_t err;
  bool approx;
} entry_t;

// État gardé quand on quitte l'application (dans g_app)
typedef struct {
  entry_t h[HMAX];
  int hn;
  editor_t ed;
  char ans[OUT_MAX];  // dernier résultat, en pleine précision
  vars_t vars;        // variables mémorisées (« 3→a »)
} calc_state_t;
#define CS ((calc_state_t *)g_app.c)
#define H (CS->h)
#define hn (CS->hn)
#define ED (CS->ed)
// Couleurs de l'historique : sélection bleutée et filet entre les calculs
#define C_HSEL RGB(0xdc, 0xe5, 0xf2)
#define C_HSEP RGB(0xcd, 0xd5, 0xe0)
// Fond des calculs, en alternance : blanc et blanc légèrement bleuté
#define C_HALT RGB(0xf2, 0xf5, 0xfa)
static int sel = -1, part = 0;  // part 0 = résultat, 1 = saisie
static int bottom = -1;         // entrée affichée tout en bas
static int hscroll = 0;         // décalage horizontal de la partie choisie
#define AVAIL (SCR_W - 14)      // largeur utile d'une ligne


static void arena_reset(arena_t *a) {
  a->buf = g_work.c;
  a->size = WORK_SIZE;
  a->used = 0;
}

// Ajoute t à la fin de b (taille n)
static void str_cat(char *b, size_t n, const char *t) {
  size_t l = strlen(b);
  while (*t && l + 1 < n) b[l++] = *t++;
  b[l] = 0;
}

/* Mise en page d'un texte de calcul. L'arbre du calcul est rangé en haut de
 * la zone libre et oublié ensuite : seule la mise en page reste. Si la place
 * manque, le texte est écrit en ligne. */
static dnode_t s_dots = {D_TEXT, "\xe2\x80\xa6"};
static dnode_t *lay_src(const char *src, arena_t *ar) {
  if (!g_settings.linear) {
    size_t free = ar->size - ar->used, half = (free / 2) & ~(size_t)7;
    arena_t tmp = {ar->buf + ar->used + half, free - half, 0};
    size_t keep = ar->size, mark = ar->used;
    ar->size = ar->used + half;
    node_t *n = parse(src, &tmp);
    dnode_t *d = n ? lay_expr(n, ar) : NULL;
    bool full = ar->size - ar->used < 64;
    ar->size = keep;
    if (d && !full) return d;
    ar->used = mark;
  }
  size_t l = strlen(src) + 1;
  char *c = arena_alloc(ar, l);
  dnode_t *d = c ? lay_text(memcpy(c, src, l), ar) : NULL;
  return d ? d : &s_dots;
}

typedef struct { dnode_t *in, *out, *out2; int hin, hout; } built_t;

/* Résultat : « exact = décimal » sur une ligne, ou sur deux lignes
 * (la valeur décimale en dessous) quand c'est trop large */
static built_t build(int i, arena_t *ar) {
  const entry_t *e = &H[i];
  built_t b;
  b.in = lay_src(e->in, ar);
  b.out2 = NULL;
  if (e->err) {
    b.out = lay_text(err_text((err_t)e->err), ar);
    if (!b.out) b.out = &s_dots;
  } else {
    b.out = lay_src(e->out, ar);
    if (e->alt[0]) {
      dnode_t *sign = lay_text(e->approx ? "\xe2\x89\x88 " : "= ", ar), *alt = lay_src(e->alt, ar);
      dnode_t *one = lay_row2(lay_row2(b.out, lay_text(" ", ar), ar), lay_row2(sign, alt, ar), ar);
      if (one) lay_measure(one, false);
      if (one && one->w <= SCR_W - 14) b.out = one;
      else b.out2 = lay_row2(sign, alt, ar);
    }
  }
  lay_measure(b.in, false);
  lay_measure(b.out, false);
  b.hin = b.in->h + 8;
  b.hout = b.out->h + 8;
  if (b.out2) {
    lay_measure(b.out2, false);
    b.hout += b.out2->h + 4;
  }
  return b;
}

// Dépassement (en points) de la partie choisie ; 0 si elle tient à l'écran
static int sel_overflow(void) {
  if (sel < 0) return 0;
  arena_t ar;
  arena_reset(&ar);
  built_t b = build(sel, &ar);
  int w = part ? b.in->w : b.out->w;
  if (!part && b.out2 && b.out2->w > w) w = b.out2->w;
  return w > AVAIL ? w - AVAIL : 0;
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
    color_t base = i % 2 ? C_HALT : C_WHITE;
    color_t bg = sOut ? C_HSEL : base;
    fill(0, y, SCR_W, b.hout, bg);
    // trop large : début affiché, puis défilement avec les flèches
    int x = SCR_W - 8 - b.out->w;
    if (x < 6) x = 6 - (sOut ? hscroll : 0);
    lay_draw(b.out, x, y + 4, false, H[i].err ? C_CORAL : C_INK, bg);
    if (b.out2) {
      x = SCR_W - 8 - b.out2->w;
      if (x < 6) x = 6 - (sOut ? hscroll : 0);
      lay_draw(b.out2, x, y + 8 + b.out->h, false, C_INK, bg);
    }
    if (sOut && b.out->w > AVAIL) {  // repères de défilement
      int cy = y + 4 + b.out->h / 2;
      if (hscroll > 0)
        for (int k = 0; k < 4; k++) fill(1 + k, cy - k, 1, 2 * k + 1, C_ACC);
      if (hscroll < b.out->w - AVAIL) chevron_draw(SCR_W - 6, cy);
    }
    // Saisie (alignée à gauche)
    y -= b.hin;
    bg = sIn ? C_HSEL : base;
    fill(0, y, SCR_W, b.hin, bg);
    lay_draw(b.in, 6 - (sIn ? hscroll : 0), y + 4, false, C_INK, bg);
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

static void push(const char *in, const vres_t *r) {
  if (hn == HMAX) {
    memmove(H, H + 1, sizeof(entry_t) * (HMAX - 1));
    hn--;
  }
  entry_t *e = &H[hn++];
  strncpy(e->in, in, ED_MAX);
  e->in[ED_MAX] = 0;
  strcpy(e->out, r->out);
  strcpy(e->alt, r->alt);
  e->err = (int8_t)r->err;
  e->approx = r->approx;
}

// Résultat de travail, dans la zone libre de g_app (pas de mémoire statique en plus)
#define VRES ((vres_t *)APP_FREE(sizeof(calc_state_t)))

static bool compute(const char *src) {
  vres_t *rp = VRES;
#define r (*rp)
  char in[ED_MAX + 1];
  strcpy(in, src);  // src peut être une entrée de l'historique
  val_compute(in, CS->ans, &r);
  if (r.err == ERR_SYNTAX || r.err == ERR_X) {
    draw_all(true);
    toast(r.err == ERR_X ? "x n'a pas de valeur ici" : "Erreur de syntaxe");
    return false;
  }
  push(in, &r);
  if (r.err == ERR_NONE) strcpy(CS->ans, r.ans);
  return true;
#undef r
}

typedef struct { const char *label, *ins; } tool_t;
static const tool_t T_ANALYSE[] = {
    {"diff(f,x,a)    nombre d\xc3\xa9riv\xc3\xa9", "diff("},
    {"int(f,x,a,b)   int\xc3\xa9grale", "int("},
    {"sum(f,k,m,n)   somme", "sum("},
    {"product(f,k,m,n)  produit", "product("},
    {"abs(x)         valeur absolue", "abs("},
    {"root(x,n)      racine n-i" E_GRAVE "me", "root("},
    {"log(x,b)       logarithme de base b", "log("},
};
static const tool_t T_CPLX[] = {
    {"i              nombre imaginaire", "i"},
    {"re(z)          partie r" E_AIGU "elle", "re("},
    {"im(z)          partie imaginaire", "im("},
    {"arg(z)         argument", "arg("},
    {"conj(z)        conjugu" E_AIGU, "conj("},
    {"abs(z)         module", "abs("},
};
static const tool_t T_ARITH[] = {
    {"gcd(a,b)       PGCD", "gcd("},
    {"lcm(a,b)       PPCM", "lcm("},
    {"rem(a,b)       reste", "rem("},
    {"quo(a,b)       quotient", "quo("},
    {"floor(x)       partie enti" E_GRAVE "re", "floor("},
    {"ceil(x)        arrondi sup" E_AIGU "rieur", "ceil("},
    {"round(x,n)     arrondi", "round("},
    {"0b             nombre binaire", "0b"},
    {"0x             nombre hexad" E_AIGU "cimal", "0x"},
};
static const tool_t T_PROBA[] = {
    {"x!             factorielle", "!"},
    {"binomial(n,k)  combinaisons", "binomial("},
    {"permute(n,k)   arrangements", "permute("},
};
static const tool_t T_MAT[] = {
    {"[[1,2][3,4]]   nouvelle matrice", "[["},
    {"det(M)         d" E_AIGU "terminant", "det("},
    {"inverse(M)     inverse", "inverse("},
    {"transpose(M)   transpos" E_AIGU "e", "transpose("},
    {"trace(M)       trace", "trace("},
    {"dim(M)         dimensions", "dim("},
    {"identity(n)    matrice identit" E_AIGU, "identity("},
    {"ref(M)         forme " E_AIGU "chelonn" E_AIGU "e", "ref("},
    {"rref(M)        forme r" E_AIGU "duite", "rref("},
};
static const tool_t T_LIST[] = {
    {"{1,2,3}        nouvelle liste", "{"},
    {"mean(L)        moyenne", "mean("},
    {"med(L)         m" E_AIGU "diane", "med("},
    {"min(L)         minimum", "min("},
    {"max(L)         maximum", "max("},
    {"sum(L)         somme", "sum("},
    {"product(L)     produit", "product("},
    {"var(L)         variance", "var("},
    {"stddev(L)      " E_AIGU "cart type", "stddev("},
    {"sort(L)        tri croissant", "sort("},
    {"dim(L)         taille", "dim("},
    {"sequence(f,k,n)  liste f(1)\xe2\x80\xa6" "f(n)", "sequence("},
};
static const tool_t T_HYP[] = {
    {"sinh(x)", "sinh("}, {"cosh(x)", "cosh("}, {"tanh(x)", "tanh("},
    {"e              constante d'Euler", "e"},
};
static const tool_t T_VAR[] = {
    {"\xe2\x86\x92" "a          ranger dans a", "\xe2\x86\x92"},
    {"\xe2\x86\x92_unit\xc3\xa9     convertir", "\xe2\x86\x92_"},
};
#define TN(t) (int)(sizeof(t) / sizeof((t)[0]))
static const struct { const char *name; const tool_t *t; int n; } CATS[] = {
    {"Analyse", T_ANALYSE, TN(T_ANALYSE)},
    {"Nombres complexes", T_CPLX, TN(T_CPLX)},
    {"Arithm" E_AIGU "tique", T_ARITH, TN(T_ARITH)},
    {"Probabilit" E_AIGU "s", T_PROBA, TN(T_PROBA)},
    {"Matrices", T_MAT, TN(T_MAT)},
    {"Listes", T_LIST, TN(T_LIST)},
    {"Unit" E_AIGU "s", NULL, 0},
    {"Trigonom" E_AIGU "trie hyperbolique", T_HYP, TN(T_HYP)},
    {"Variables et conversions", T_VAR, TN(T_VAR)},
};

// Unités d'une catégorie : « km   kilomètre »
static void unit_menu(void) {
  char lines[16][40];
  const char *items[16];
  g_menu_sub = true;
  int ci = menu("Unit" E_AIGU "s", UNIT_CATS, UNIT_NCATS, 0);
  if (ci < 0) return;
  int idx[16], n = 0;
  for (int i = 0; i < UNIT_COUNT && n < 16; i++) {
    if (UNITS[i].cat != ci) continue;
    // nom de l'unité, aligné sur 7 caractères (µ et Ω comptent pour un)
    int w = 0;
    lines[n][0] = 0;
    str_cat(lines[n], sizeof lines[n], UNITS[i].name);
    for (const char *c = UNITS[i].name; *c; c++) w += ((unsigned char)*c & 0xC0) != 0x80;
    while (w++ < 7) str_cat(lines[n], sizeof lines[n], " ");
    str_cat(lines[n], sizeof lines[n], UNITS[i].label);
    items[n] = lines[n];
    idx[n++] = i;
  }
  int c = menu(UNIT_CATS[ci], items, n, 0);
  if (c < 0) return;
  ed_insert(&ED, "_");
  ed_insert(&ED, UNITS[idx[c]].name);
}

static void toolbox(void) {
  const char *names[TN(CATS)];
  for (int i = 0; i < TN(CATS); i++) names[i] = CATS[i].name;
  static int last = 0;
  g_menu_sub = true;
  int k = menu("Outils", names, TN(CATS), last);
  if (k < 0) return;
  last = k;
  if (!CATS[k].t) { unit_menu(); return; }
  const char *items[16];
  for (int i = 0; i < CATS[k].n; i++) items[i] = CATS[k].t[i].label;
  int c = menu(CATS[k].name, items, CATS[k].n, 0);
  if (c >= 0) ed_insert(&ED, CATS[k].t[c].ins);
}

/* « Plus de résultats » (flèche droite sur un résultat) : écritures en
 * binaire et en hexadécimal, facteurs premiers, nombre mixte, module et
 * argument, formes d'un nombre complexe, déterminant d'une matrice… */
static char (*s_more)[OUT_MAX];  // sur la pile de more_results
static int s_nmore;

static void more_add(const char *label, const char *val) {
  if (s_nmore >= 8 || !val[0]) return;
  snprintf(s_more[s_nmore++], OUT_MAX, "%s%s", label, val);
}
static void more_calc(const char *label, const char *fmt, const char *arg, int cplx) {
  vres_t *rp = VRES;
#define r (*rp)
  char src[ED_MAX + 1];
  snprintf(src, sizeof src, fmt, arg);
  int keep = g_settings.complex;
  if (cplx >= 0) g_settings.complex = cplx;
  val_compute(src, CS->ans, &r);
  g_settings.complex = keep;
  if (r.err) return;
  char line[OUT_MAX];
  snprintf(line, sizeof line, "%s%s", r.out, r.alt[0] ? (r.approx ? " \xe2\x89\x88 " : " = ") : "");
  if (r.alt[0]) str_cat(line, sizeof line, r.alt);
  more_add(label, line);
#undef r
}

// Entier signé écrit en décimal au début de s ; renvoie la fin, NULL si aucun chiffre
static const char *read_int(const char *s, long long *v) {
  bool neg = *s == '-';
  if (neg) s++;
  if (*s < '0' || *s > '9') return NULL;
  long long x = 0;
  while (*s >= '0' && *s <= '9') {
    if (x > 922337203685477579LL) return NULL;
    x = x * 10 + (*s++ - '0');
  }
  *v = neg ? -x : x;
  return s;
}

// Entier en base 2, 10 ou 16 (sans dépendre de %llu / %llX)
static void utoa_base(unsigned long long u, int base, char *out) {
  char t[70];
  int n = 0;
  do {
    t[n++] = "0123456789ABCDEF"[u % base];
    u /= base;
  } while (u && n < 68);
  for (int i = 0; i < n; i++) out[i] = t[n - 1 - i];
  out[n] = 0;
}

static void more_results(const entry_t *e) {
  char more[8][OUT_MAX];
  s_more = more;
  s_nmore = 0;
  const char *o = e->out;
  char b[80];
  bool cplx = strchr(o, 'i') != NULL;
  if (o[0] == '[') {
    more_calc("D" E_AIGU "terminant : ", "det(%s)", o, -1);
    more_calc("Trace : ", "trace(%s)", o, -1);
    more_calc("Inverse : ", "inverse(%s)", o, -1);
    more_calc("Forme r" E_AIGU "duite : ", "rref(%s)", o, -1);
  } else if (o[0] == '{') {
    more_calc("Moyenne : ", "mean(%s)", o, -1);
    more_calc("Somme : ", "sum(%s)", o, -1);
    more_calc("Tri" E_AIGU "e : ", "sort(%s)", o, -1);
  } else if (cplx) {
    more_calc("Module : ", "abs(%s)", o, -1);
    more_calc("Argument : ", "arg(%s)", o, -1);
    more_calc("Alg" E_AIGU "brique : ", "%s", o, CPLX_ALG);
    more_calc("Exponentielle : ", "%s", o, CPLX_EXP);
  } else if (!strchr(o, '_')) {
    long long v = 0;
    const char *end = read_int(o, &v);
    if (end && *end == 0 && v != 0) {
      unsigned long long u = v < 0 ? -(unsigned long long)v : (unsigned long long)v;
      char digits[70];
      utoa_base(u, 2, digits);
      snprintf(b, sizeof b, "%s0b%s", v < 0 ? "-" : "", digits);
      more_add("Binaire : ", b);
      utoa_base(u, 16, digits);
      snprintf(b, sizeof b, "%s0x%s", v < 0 ? "-" : "", digits);
      more_add("Hexad" E_AIGU "cimal : ", b);
      // décomposition en facteurs premiers
      b[0] = 0;
      if (v < 0) strcpy(b, "-");
      for (unsigned long long p = 2, t = u; t > 1; p++) {
        if (p * p > t) p = t;
        int k = 0;
        while (t % p == 0) { t /= p; k++; }
        if (!k) continue;
        size_t l = strlen(b);
        if (l && b[l - 1] != '-') str_cat(b, sizeof b, "\xc3\x97");
        char f[40];
        utoa_base(p, 10, f);
        if (k > 1) snprintf(f + strlen(f), sizeof f - strlen(f), "^%d", k);
        str_cat(b, sizeof b, f);
      }
      if (u > 1) more_add("Facteurs premiers : ", b);
    } else {
      long long p, q;
      const char *m = read_int(o, &p);
      const char *t = m && *m == '/' ? read_int(m + 1, &q) : NULL;
      if (t && *t == 0 && q > 0) {
        long long ip = p / q, rp = p % q;
        if (ip != 0) {
          snprintf(b, sizeof b, "%lld %lld/%lld", ip, rp < 0 ? -rp : rp, q);
          more_add("Nombre fractionnaire : ", b);
        }
      }
      if (e->alt[0]) more_add("D" E_AIGU "cimal : ", e->alt);
    }
  }
  if (s_nmore == 0) {
    toast("Pas d'autre r" E_AIGU "sultat");
    return;
  }
  const char *items[8];
  for (int i = 0; i < s_nmore; i++) items[i] = s_more[i];
  int c = menu("Plus de r" E_AIGU "sultats", items, s_nmore, 0);
  if (c < 0) return;
  const char *v = strstr(s_more[c], " : ");
  v = v ? v + 3 : s_more[c];
  char ins[OUT_MAX];
  strncpy(ins, v, sizeof ins - 1);
  ins[sizeof ins - 1] = 0;
  char *eq = strstr(ins, " = ");
  if (!eq) eq = strstr(ins, " \xe2\x89\x88 ");
  if (eq) *eq = 0;
  ed_insert(&ED, ins);
  sel = -1;
}

void app_calculs(void) {
  _Static_assert(((sizeof(calc_state_t) + 7) & ~7) + sizeof(vres_t) <= APP_SIZE, "g_app trop petit");
  app_load("calculs", sizeof(calc_state_t));
  g_vars = &CS->vars;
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
      int over = (ev == K_LEFT || ev == K_RIGHT) ? sel_overflow() : 0;
      if (ev != K_LEFT && ev != K_RIGHT) hscroll = 0;
      if (ev == K_RIGHT && hscroll < over) {
        hscroll = hscroll + 60 < over ? hscroll + 60 : over;
      } else if (ev == K_LEFT && hscroll > 0) {
        hscroll = hscroll > 60 ? hscroll - 60 : 0;
      } else if (ev == K_UP) {
        if (part == 0) part = 1;
        else if (sel > 0) { sel--; part = 0; }
      } else if (ev == K_DOWN) {
        if (part == 1) part = 0;
        else if (sel < hn - 1) { sel++; part = 1; }
        else sel = -1;
      } else if (ev == K_OK || ev == K_EXE) {
        if (part == 1) ed_insert(&ED, H[sel].in);
        else if (!H[sel].err) ed_insert(&ED, H[sel].out);
        sel = -1;
      } else if (ev == K_RIGHT && part == 0 && !H[sel].err) {
        more_results(&H[sel]);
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
          hscroll = 0;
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
      case K_VAR: {
        // ans et variables mémorisées
        char lines[VAR_SLOTS][VAR_LEN + 8];
        const char *items[VAR_SLOTS + 1] = {"ans"};
        int n = 1, which[VAR_SLOTS + 1];
        for (int i = 0; i < VAR_SLOTS; i++) {
          if (!CS->vars.name[i]) continue;
          snprintf(lines[n - 1], sizeof lines[0], "%c = %s", CS->vars.name[i], CS->vars.txt[i]);
          items[n] = lines[n - 1];
          which[n++] = i;
        }
        int c = menu("Variables", items, n, 0);
        if (c == 0) ed_insert(&ED, "ans");
        else if (c > 0) {
          char v[2] = {CS->vars.name[which[c]], 0};
          ed_insert(&ED, v);
        }
        draw_all(caret);
        break;
      }
      default:
        if (ed_key(&ED, ev)) draw_input(caret);
    }
  }
}
