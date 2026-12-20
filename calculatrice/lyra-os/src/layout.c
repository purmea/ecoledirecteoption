#include "compat.h"
#include "layout.h"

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

static bool implicit_ok(const node_t *a, const node_t *b) {
  while (a->t == N_NEG && a->a) a = a->a;  // « -3i » s'écrit sans ×
  if (a->t != N_NUM) return false;
  switch (b->t) {
    case N_PI: case N_E: case N_X: case N_ANS: case N_FUNC: case N_SQRT: case N_SEQ: case N_I: return true;
    case N_POW: return b->a->t != N_NUM;
    default: return false;
  }
}

dnode_t *lay_expr(const node_t *n, arena_t *ar) {
  if (!n) return lay_text("?", ar);
  dnode_t *r, *a, *b;
  switch (n->t) {
    case N_NUM: return lay_text(n->lit ? n->lit : "?", ar);
    case N_PI: return lay_text("\xcf\x80", ar);
    case N_E: return lay_text("e", ar);
    case N_X: return lay_text(g_expr_seq ? "n" : "x", ar);
    case N_ANS: return lay_text("ans", ar);
    case N_I: return lay_text("i", ar);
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
      if (!implicit_ok(n->a, n->b)) add(r, lay_text("\xc3\x97", ar));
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
      r = row(ar);
      add(r, lay_text(FUNC_NAMES[n->f], ar));
      a = lay_expr(n->a, ar);
      if (n->argc == 2) {
        dnode_t *args = row(ar);
        add(args, a);
        add(args, lay_text(",", ar));
        add(args, lay_expr(n->b, ar));
        a = args;
      }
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

void lay_draw(const dnode_t *d, int x, int y, bool small, color_t fg, color_t bg) {
  if (!d) return;
  int cw = CW(small), ch = CH(small);
  switch (d->t) {
    case D_TEXT:
      text(d->s, x, y + d->mid - ch / 2, !small, fg, bg);
      break;
    case D_ROW:
      for (dnode_t *c = d->a; c; c = c->next) {
        lay_draw(c, x, y + d->mid - c->mid, small, fg, bg);
        x += c->w;
      }
      break;
    case D_FRAC:
      lay_draw(d->a, x + (d->w - d->a->w) / 2, y, small, fg, bg);
      fill(x + 1, y + d->a->h + 2, d->w - 2, 1, fg);
      lay_draw(d->b, x + (d->w - d->b->w) / 2, y + d->a->h + 5, small, fg, bg);
      break;
    case D_POW: {
      int ov = pow_ov(d), y0 = d->b->h - ov;
      lay_draw(d->a, x, y + y0, small, fg, bg);
      lay_draw(d->b, x + d->a->w + 1, y, true, fg, bg);
      break;
    }
    case D_SQRT: {
      int h = d->h, m = y + h / 2 + 1;
      line(x, m + 1, x + 2, m, fg);
      line(x + 2, m, x + 4, y + h - 1, fg);
      line(x + 4, y + h - 1, x + 7, y, fg);
      fill(x + 7, y, d->w - 8, 1, fg);
      lay_draw(d->a, x + 8, y + 3, small, fg, bg);
      break;
    }
    case D_PAREN:
      if (d->a->h <= ch) {
        int ty = y + d->mid - ch / 2;
        text("(", x, ty, !small, fg, bg);
        lay_draw(d->a, x + cw, y + d->mid - d->a->mid, small, fg, bg);
        text(")", x + cw + d->a->w, ty, !small, fg, bg);
      } else {
        int h = d->h;
        for (int r = 0; r < h; r++) {
          double t = 2.0 * r / (h - 1) - 1;
          int dx = (int)(3.5 * t * t + 0.5);
          pixel(x + 1 + dx, y + r, fg);
          pixel(x + d->w - 2 - dx, y + r, fg);
        }
        lay_draw(d->a, x + 6, y + 1, small, fg, bg);
      }
      break;
  }
}
