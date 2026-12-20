#include "compat.h"
#include "layout.h"
#include "unites.h"

#include <stdio.h>
#include <string.h>

static dnode_t *dn(arena_t *ar, dtype_t t) {
  dnode_t *d = arena_alloc(ar, sizeof(dnode_t));
  if (d) d->t = t;
  return d;
}

dnode_t *lay_text(const char *s, arena_t *ar) {
  dnode_t *d = dn(ar, D_TEXT);
  if (d) d->s = s;
  return d;
}

static dnode_t *tcopy(const char *s, arena_t *ar) {
  size_t n = strlen(s) + 1;
  char *c = arena_alloc(ar, n);
  if (!c) return NULL;
  memcpy(c, s, n);
  return lay_text(c, ar);
}

static dnode_t *row(arena_t *ar) { return dn(ar, D_ROW); }
static void add(dnode_t *r, dnode_t *c) {
  if (!r || !c) return;
  if (!r->a) { r->a = c; return; }
  dnode_t *p = r->a;
  while (p->next) p = p->next;
  p->next = c;
}
dnode_t *lay_row2(dnode_t *a, dnode_t *b, arena_t *ar) {
  dnode_t *r = row(ar);
  add(r, a);
  add(r, b);
  return r;
}
static dnode_t *bin(arena_t *ar, dtype_t t, dnode_t *a, dnode_t *b) {
  dnode_t *d = dn(ar, t);
  if (d) { d->a = a; d->b = b; }
  return d;
}
static dnode_t *paren(arena_t *ar, dnode_t *c) { return bin(ar, D_PAREN, c, NULL); }

static int prec(const node_t *n) {
  switch (n->t) {
    case N_ADD: case N_SUB: return 1;
    case N_MUL: case N_NEG: return 2;
    case N_DIV: return 3;
    case N_POW: return 4;
    case N_FACT: return 5;
    default: return 6;
  }
}

static bool unitish(const node_t *b) { return b->t == N_UNIT || (b->t == N_POW && b->a->t == N_UNIT); }

// Multiplication sans × : « 2π », « 3x », « √(2)i », « 2√(3) »
static bool implicit_ok(const node_t *a, const node_t *b) {
  while (a->t == N_NEG && a->a) a = a->a;  // « -3i » s'écrit sans ×
  while (a->t == N_MUL && a->b) a = a->b;  // facteur le plus à droite
  if (b->t == N_I)
    return a->t == N_NUM || a->t == N_SQRT || a->t == N_PI || a->t == N_E || a->t == N_VAR || a->t == N_X;
  if (a->t != N_NUM && a->t != N_SQRT) return false;
  switch (b->t) {
    case N_PI: case N_E: case N_X: case N_VAR: case N_I: return true;
    case N_ANS: case N_FUNC: case N_SEQ: return a->t == N_NUM;
    case N_SQRT: return a->t == N_NUM;
    case N_POW: return b->a->t != N_NUM && b->a->t != N_LIST && b->a->t != N_MAT;
    default: return false;
  }
}

static dnode_t *big(arena_t *ar, const char *sym, dnode_t *lo, dnode_t *hi) {
  dnode_t *d = bin(ar, D_BIG, lo, hi);
  if (d) d->s = sym;
  return d;
}

static dnode_t *letter(const node_t *v, arena_t *ar) {
  char b[2] = {(char)(v->t == N_X ? (g_expr_seq ? 'n' : 'x') : 'a' + v->idx), 0};
  return tcopy(b, ar);
}

// Somme, produit, intégrale et dérivée écrits comme en mathématiques
static dnode_t *lay_analysis(const node_t *n, arena_t *ar) {
  const node_t *f = n->a, *v = n->b, *lo = arg3(n), *hi = arg4(n);
  dnode_t *r = row(ar), *body = lay_expr(f, ar);
  if (n->f == F_DIFF) {
    add(r, bin(ar, D_FRAC, lay_text("d", ar), lay_row2(lay_text("d", ar), letter(v, ar), ar)));
    dnode_t *at = row(ar);
    add(at, letter(v, ar));
    add(at, lay_text("=", ar));
    add(at, lay_expr(lo, ar));
    add(r, bin(ar, D_SUB, paren(ar, body), at));
    return r;
  }
  if (prec(f) <= (n->f == F_INT ? 1 : 3)) body = paren(ar, body);
  if (n->f == F_INT) {
    add(r, big(ar, "\xe2\x88\xab", lay_expr(lo, ar), lay_expr(hi, ar)));
    add(r, body);
    add(r, lay_text(" d", ar));
    add(r, letter(v, ar));
    return r;
  }
  dnode_t *low = row(ar);
  add(low, letter(v, ar));
  add(low, lay_text("=", ar));
  add(low, lay_expr(lo, ar));
  add(r, big(ar, n->f == F_SUM ? "\xce\xa3" : "\xce\xa0", low, lay_expr(hi, ar)));
  add(r, body);
  return r;
}

// Éléments séparés par des virgules
static void add_items(dnode_t *r, const node_t *c, arena_t *ar) {
  for (bool first = true; c; c = c->next, first = false) {
    if (!first) add(r, lay_text(",", ar));
    add(r, lay_expr(c, ar));
  }
}

dnode_t *lay_expr(const node_t *n, arena_t *ar) {
  if (!n) return lay_text("?", ar);
  dnode_t *r, *a, *b;
  switch (n->t) {
    case N_NUM: return n->lit ? tcopy(n->lit, ar) : lay_text("?", ar);
    case N_PI: return lay_text("\xcf\x80", ar);
    case N_E: return lay_text("e", ar);
    case N_X: return lay_text(g_expr_seq ? "n" : "x", ar);
    case N_ANS: return lay_text("ans", ar);
    case N_I: return lay_text("i", ar);
    case N_VAR: return letter(n, ar);
    case N_UNIT: return lay_text(UNITS[n->idx].name, ar);
    case N_LIST:
      r = row(ar);
      add(r, lay_text("{", ar));
      add_items(r, n->a, ar);
      add(r, lay_text("}", ar));
      return r;
    case N_MAT: {
      dnode_t *m = dn(ar, D_MAT), *last = NULL;
      if (!m) return NULL;
      m->rows = n->argc;
      m->cols = n->idx;
      for (const node_t *rw = n->a; rw; rw = rw->next)
        for (const node_t *c = rw->a; c; c = c->next) {
          dnode_t *d = lay_expr(c, ar);
          if (!d) return NULL;
          if (last) last->next = d; else m->a = d;
          last = d;
        }
      return m;
    }
    case N_CONV:
      r = row(ar);
      add(r, lay_expr(n->a, ar));
      add(r, lay_text("\xe2\x86\x92", ar));
      add(r, lay_expr(n->b, ar));
      return r;
    case N_NEG:
      a = lay_expr(n->a, ar);
      if (prec(n->a) <= 2) a = paren(ar, a);
      return lay_row2(lay_text("-", ar), a, ar);
    case N_ADD: case N_SUB:
      a = lay_expr(n->a, ar);
      b = lay_expr(n->b, ar);
      if (n->b->t == N_NEG || (n->t == N_SUB && prec(n->b) <= 1)) b = paren(ar, b);
      r = row(ar);
      add(r, a);
      add(r, lay_text(n->t == N_ADD ? "+" : "-", ar));
      add(r, b);
      return r;
    case N_MUL:
      a = lay_expr(n->a, ar);
      b = lay_expr(n->b, ar);
      if (prec(n->a) < 2) a = paren(ar, a);
      if (prec(n->b) <= 2) b = paren(ar, b);
      r = row(ar);
      add(r, a);
      if (unitish(n->b)) add(r, lay_text(" ", ar));
      else if (!implicit_ok(n->a, n->b)) add(r, lay_text("\xc3\x97", ar));
      add(r, b);
      return r;
    case N_DIV:
      return bin(ar, D_FRAC, lay_expr(n->a, ar), lay_expr(n->b, ar));
    case N_POW:
      a = lay_expr(n->a, ar);
      if (prec(n->a) < 6) a = paren(ar, a);
      return bin(ar, D_POW, a, lay_expr(n->b, ar));
    case N_FACT:
      a = lay_expr(n->a, ar);
      if (prec(n->a) < 6) a = paren(ar, a);
      return lay_row2(a, lay_text("!", ar), ar);
    case N_SQRT:
      return bin(ar, D_SQRT, lay_expr(n->a, ar), NULL);
    case N_FUNC:
      if (n->f == F_DIFF || n->f == F_INT || ((n->f == F_SUM || n->f == F_PROD) && n->argc == 4))
        return lay_analysis(n, ar);
      r = row(ar);
      add(r, lay_text(FUNC_NAMES[n->f], ar));
      a = row(ar);
      add_items(a, n->a, ar);
      add(r, paren(ar, a));
      return r;
    case N_SEQ: {
      static const char *const SN[] = {"u", "v", "w"};
      r = row(ar);
      add(r, lay_text(SN[n->argc % 3], ar));
      add(r, paren(ar, lay_expr(n->a, ar)));
      return r;
    }
  }
  return lay_text("?", ar);
}

dnode_t *lay_num(num_t v, arena_t *ar) {
  char b[48];
  long long an;
  dnode_t *num, *r;
  switch (v.k) {
    case NK_Q:
      if (v.d == 1) {
        snprintf(b, sizeof b, "%lld", (long long)v.n);
        return tcopy(b, ar);
      }
      an = v.n < 0 ? -(long long)v.n : (long long)v.n;
      snprintf(b, sizeof b, "%lld", an);
      num = tcopy(b, ar);
      snprintf(b, sizeof b, "%lld", (long long)v.d);
      r = bin(ar, D_FRAC, num, tcopy(b, ar));
      return v.n < 0 ? lay_row2(lay_text("-", ar), r, ar) : r;
    case NK_SURD:
    case NK_PI:
      an = v.n < 0 ? -(long long)v.n : (long long)v.n;
      num = row(ar);
      if (an != 1) {
        snprintf(b, sizeof b, "%lld", an);
        add(num, tcopy(b, ar));
      }
      if (v.k == NK_SURD) {
        snprintf(b, sizeof b, "%lld", (long long)v.r);
        add(num, bin(ar, D_SQRT, tcopy(b, ar), NULL));
      } else {
        add(num, lay_text("\xcf\x80", ar));
      }
      r = num;
      if (v.d != 1) {
        snprintf(b, sizeof b, "%lld", (long long)v.d);
        r = bin(ar, D_FRAC, num, tcopy(b, ar));
      }
      return v.n < 0 ? lay_row2(lay_text("-", ar), r, ar) : r;
    case NK_D:
      fmt_result(v.v, b);
      return tcopy(b, ar);
    default:
      return lay_text(err_text(v.err), ar);
  }
}

#define CW(s) ((s) ? FONT_SW : FONT_LW)
#define CH(s) ((s) ? FONT_SH : FONT_LH)

static int pow_ov(const dnode_t *d) {
  int ov = d->a->h / 2;
  if (ov > d->b->h - 4) ov = d->b->h - 4;
  return ov;
}

void lay_measure(dnode_t *d, bool small) {
  if (!d) return;
  int cw = CW(small), ch = CH(small);
  switch (d->t) {
    case D_TEXT:
      d->w = text_len(d->s) * cw;
      d->h = ch;
      d->mid = ch / 2;
      break;
    case D_ROW: {
      int above = 0, below = 0, w = 0;
      for (dnode_t *c = d->a; c; c = c->next) {
        lay_measure(c, small);
        w += c->w;
        if (c->mid > above) above = c->mid;
        if (c->h - c->mid > below) below = c->h - c->mid;
      }
      if (!d->a) { above = ch / 2; below = ch - above; }
      d->w = w;
      d->h = above + below;
      d->mid = above;
      break;
    }
    case D_FRAC:
      lay_measure(d->a, small);
      lay_measure(d->b, small);
      d->w = (d->a->w > d->b->w ? d->a->w : d->b->w) + 6;
      d->h = d->a->h + 5 + d->b->h;
      d->mid = d->a->h + 2;
      break;
    case D_POW: {
      lay_measure(d->a, small);
      lay_measure(d->b, true);
      int y0 = d->b->h - pow_ov(d);
      d->w = d->a->w + d->b->w + 1;
      d->h = y0 + d->a->h;
      d->mid = y0 + d->a->mid;
      break;
    }
    case D_SQRT:
      lay_measure(d->a, small);
      d->w = d->a->w + 10;
      d->h = d->a->h + 3;
      d->mid = d->a->mid + 3;
      break;
    case D_BIG:
      lay_measure(d->a, true);
      lay_measure(d->b, true);
      d->w = cw + 2;
      if (d->a->w + 2 > d->w) d->w = d->a->w + 2;
      if (d->b->w + 2 > d->w) d->w = d->b->w + 2;
      d->h = d->b->h + ch + d->a->h;
      d->mid = d->b->h + ch / 2;
      break;
    case D_SUB:
      lay_measure(d->a, small);
      lay_measure(d->b, true);
      d->w = d->a->w + d->b->w + 1;
      d->h = d->a->h + d->b->h / 2;
      d->mid = d->a->mid;
      break;
    case D_MAT: {
      int gap = small ? 6 : 10, w = 12 + gap * (d->cols - 1), h = 4 + 3 * (d->rows - 1);
      dnode_t *c = d->a;
      for (int i = 0; i < d->rows; i++) {
        int above = 0, below = 0;
        for (int j = 0; j < d->cols && c; j++, c = c->next) {
          lay_measure(c, small);
          if (c->mid > above) above = c->mid;
          if (c->h - c->mid > below) below = c->h - c->mid;
        }
        h += above + below;
      }
      for (int j = 0; j < d->cols; j++) {
        int cw2 = 0;
        c = d->a;
        for (int k = 0; c; k++, c = c->next)
          if (k % d->cols == j && c->w > cw2) cw2 = c->w;
        w += cw2;
      }
      d->w = w;
      d->h = h;
      d->mid = h / 2;
      break;
    }
    case D_PAREN:
      lay_measure(d->a, small);
      if (d->a->h <= ch) {
        d->w = d->a->w + 2 * cw;
        d->h = ch > d->a->h ? ch : d->a->h;
        d->mid = d->a->mid;
      } else {
        d->w = d->a->w + 12;
        d->h = d->a->h + 2;
        d->mid = d->a->mid + 1;
      }
      break;
  }
}

static void draw_(const dnode_t *d, int x, int y, bool small, color_t fg, color_t bg);

// Expressions en chasse fixe (comme la saisie)
void lay_draw(const dnode_t *d, int x, int y, bool small, color_t fg, color_t bg) {
  bool m = text_mono(true);
  draw_(d, x, y, small, fg, bg);
  text_mono(m);
}

static void draw_(const dnode_t *d, int x, int y, bool small, color_t fg, color_t bg) {
  if (!d) return;
  int cw = CW(small), ch = CH(small);
  switch (d->t) {
    case D_TEXT:
      text(d->s, x, y + d->mid - ch / 2, !small, fg, bg);
      break;
    case D_ROW:
      for (dnode_t *c = d->a; c; c = c->next) {
        draw_(c, x, y + d->mid - c->mid, small, fg, bg);
        x += c->w;
      }
      break;
    case D_FRAC:
      draw_(d->a, x + (d->w - d->a->w) / 2, y, small, fg, bg);
      fill(x + 1, y + d->a->h + 2, d->w - 2, 1, fg);
      draw_(d->b, x + (d->w - d->b->w) / 2, y + d->a->h + 5, small, fg, bg);
      break;
    case D_POW: {
      int ov = pow_ov(d), y0 = d->b->h - ov;
      draw_(d->a, x, y + y0, small, fg, bg);
      draw_(d->b, x + d->a->w + 1, y, true, fg, bg);
      break;
    }
    case D_SQRT: {
      int h = d->h, m = y + h / 2 + 1;
      line(x, m + 1, x + 2, m, fg);
      line(x + 2, m, x + 4, y + h - 1, fg);
      line(x + 4, y + h - 1, x + 7, y, fg);
      fill(x + 7, y, d->w - 8, 1, fg);
      draw_(d->a, x + 8, y + 3, small, fg, bg);
      break;
    }
    case D_BIG:
      draw_(d->b, x + (d->w - d->b->w) / 2, y, true, fg, bg);
      text(d->s, x + (d->w - cw) / 2, y + d->b->h, !small, fg, bg);
      draw_(d->a, x + (d->w - d->a->w) / 2, y + d->b->h + ch, true, fg, bg);
      break;
    case D_SUB:
      draw_(d->a, x, y, small, fg, bg);
      draw_(d->b, x + d->a->w + 1, y + d->a->h - d->b->h / 2, true, fg, bg);
      break;
    case D_MAT: {
      int gap = small ? 6 : 10, h = d->h;
      // crochets
      fill(x + 1, y, 1, h, fg);
      fill(x + 1, y, 4, 1, fg);
      fill(x + 1, y + h - 1, 4, 1, fg);
      fill(x + d->w - 2, y, 1, h, fg);
      fill(x + d->w - 5, y, 4, 1, fg);
      fill(x + d->w - 5, y + h - 1, 4, 1, fg);
      int cx0 = x + 6, cy = y + 2;
      const dnode_t *c = d->a;
      for (int i = 0; i < d->rows; i++) {
        int above = 0, below = 0;
        const dnode_t *p = c;
        for (int j = 0; j < d->cols && p; j++, p = p->next) {
          if (p->mid > above) above = p->mid;
          if (p->h - p->mid > below) below = p->h - p->mid;
        }
        int cxx = cx0;
        for (int j = 0; j < d->cols && c; j++, c = c->next) {
          int cw2 = 0, k = 0;
          for (const dnode_t *q = d->a; q; q = q->next, k++)
            if (k % d->cols == j && q->w > cw2) cw2 = q->w;
          draw_(c, cxx + (cw2 - c->w) / 2, cy + above - c->mid, small, fg, bg);
          cxx += cw2 + gap;
        }
        cy += above + below + 3;
      }
      break;
    }
    case D_PAREN:
      if (d->a->h <= ch) {
        int ty = y + d->mid - ch / 2;
        text("(", x, ty, !small, fg, bg);
        draw_(d->a, x + cw, y + d->mid - d->a->mid, small, fg, bg);
        text(")", x + cw + d->a->w, ty, !small, fg, bg);
      } else {
        int h = d->h;
        for (int r = 0; r < h; r++) {
          double t = 2.0 * r / (h - 1) - 1;
          int dx = (int)(3.5 * t * t + 0.5);
          pixel(x + 1 + dx, y + r, fg);
          pixel(x + d->w - 2 - dx, y + r, fg);
        }
        draw_(d->a, x + 6, y + 1, small, fg, bg);
      }
      break;
  }
}
