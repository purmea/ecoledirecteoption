/* Lyra : calcul complet de l'application Calculs.
 *
 * Une valeur est un nombre complexe exact (parties réelle et imaginaire en
 * num_t, avec une unité éventuelle), une liste ou une matrice de nombres
 * complexes exacts (parties imaginaires gardées à part, seulement si besoin). Quand le calcul exact n'est pas possible, on passe en
 * décimal (complexes en double, intégrales et dérivées numériques). */
#include "compat.h"
#include "valeur.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "lyra.h"
#include "work.h"

#define NOINL __attribute__((noinline))
#define MAXEL 100  // éléments d'une liste ou d'une matrice
#define MAXDEPTH 24  // la pile de l'appareil fait 32 Ko (moins de 1 Ko par niveau)

typedef enum { V_ERR, V_NUM, V_LIST, V_MAT } vkind_t;
typedef struct { num_t re, im; } cn_t;
typedef struct {
  vkind_t k;
  err_t err;
  cn_t z;            // V_NUM (en unités du Système international)
  int8_t dim[NDIM];  // unité de z
  int rows, cols;    // V_LIST : rows = 1
  num_t *e;          // éléments (parties réelles), ligne par ligne
  num_t *ei;         // parties imaginaires (NULL : éléments tous réels)
} val_t;

vars_t *g_vars = NULL;
static arena_t *A;
static int s_deg, s_depth;
static const char *s_ans;
static bool s_cplx;  // un nombre complexe est apparu à partir de nombres réels
static struct { int v; num_t x; } s_bind[6];
static int s_nb;

static num_t Z0(void) { return nq(0, 1); }
static bool zr(num_t x) { return x.k == NK_D ? fabs(x.v) < 1e-13 : nzero(x); }

/* ---------- valeurs ---------- */

static val_t verr(err_t e) {
  val_t v;
  memset(&v, 0, sizeof v);
  v.k = V_ERR;
  v.err = e ? e : ERR_UNDEF;
  return v;
}

static val_t vcx(num_t re, num_t im) {
  if (re.k == NK_ERR) return verr(re.err);
  if (im.k == NK_ERR) return verr(im.err);
  re = nfinish(re);
  im = nfinish(im);
  if (re.k == NK_ERR || im.k == NK_ERR) return verr(ERR_UNDEF);
  if (re.k == NK_D && !isfinite(re.v)) return verr(ERR_UNDEF);
  if (im.k == NK_D && !isfinite(im.v)) return verr(ERR_UNDEF);
  if (im.k == NK_D && im.v == 0) im = Z0();
  val_t v;
  memset(&v, 0, sizeof v);
  v.k = V_NUM;
  v.z.re = re;
  v.z.im = im;
  return v;
}
static val_t vnum(num_t x) { return vcx(x, Z0()); }

static bool isreal(const val_t *v) { return v->k == V_NUM && nzero(v->z.im); }
static bool nodim(const val_t *v) {
  for (int i = 0; i < NDIM; i++)
    if (v->dim[i]) return false;
  return true;
}
static bool plain(const val_t *v) { return isreal(v) && nodim(v); }

static val_t varr(vkind_t k, int rows, int cols) {
  if (rows < 1 || cols < 1) return verr(ERR_DIM);
  if (rows * cols > MAXEL) return verr(ERR_MEM);
  val_t v;
  memset(&v, 0, sizeof v);
  v.k = k;
  v.rows = rows;
  v.cols = cols;
  v.e = arena_alloc(A, sizeof(num_t) * rows * cols);
  if (!v.e) return verr(ERR_MEM);
  return v;
}
static int count(const val_t *v) { return v->rows * v->cols; }

static cn_t cn(num_t re, num_t im) { cn_t z = {re, im}; return z; }
// Élément i (complexe)
static cn_t GE(const val_t *v, int i) { return cn(v->e[i], v->ei ? v->ei[i] : Z0()); }
// Range un élément ; les parties imaginaires ne sont créées qu'au besoin
static bool SE(val_t *v, int i, cn_t z) {
  v->e[i] = z.re;
  bool im = z.im.k == NK_ERR || !zr(z.im);
  if (im && !v->ei) {
    v->ei = arena_alloc(A, sizeof(num_t) * count(v));
    if (!v->ei) return false;
    for (int k = 0; k < count(v); k++) v->ei[k] = Z0();
  }
  if (v->ei) v->ei[i] = im ? z.im : Z0();
  return true;
}
static bool czr(cn_t z) { return zr(z.re) && zr(z.im); }
static bool arr_real(const val_t *v) {
  if (!v->ei) return true;
  for (int i = 0; i < count(v); i++)
    if (!zr(v->ei[i])) return false;
  return true;
}

// Vérifie les éléments d'une liste ou d'une matrice
static val_t vcheck(val_t v) {
  if (v.k != V_LIST && v.k != V_MAT) return v;
  for (int i = 0; i < count(&v); i++) {
    v.e[i] = nfinish(v.e[i]);
    if (v.e[i].k == NK_ERR) return verr(v.e[i].err);
    if (v.ei) {
      v.ei[i] = nfinish(v.ei[i]);
      if (v.ei[i].k == NK_ERR) return verr(v.ei[i].err);
    }
  }
  if (arr_real(&v)) v.ei = NULL;
  return v;
}

/* ---------- nombres complexes exacts ---------- */

static cn_t c_add(cn_t a, cn_t b) { return cn(nadd(a.re, b.re), nadd(a.im, b.im)); }
static cn_t c_sub(cn_t a, cn_t b) { return cn(nsub(a.re, b.re), nsub(a.im, b.im)); }
static cn_t c_mul(cn_t a, cn_t b) {
  if (nzero(a.im) && nzero(b.im)) return cn(nmul(a.re, b.re), Z0());
  return cn(nsub(nmul(a.re, b.re), nmul(a.im, b.im)), nadd(nmul(a.re, b.im), nmul(a.im, b.re)));
}
static cn_t c_div(cn_t a, cn_t b) {
  if (nzero(b.im)) return cn(ndiv(a.re, b.re), ndiv(a.im, b.re));
  num_t d = nadd(nmul(b.re, b.re), nmul(b.im, b.im));
  return cn(ndiv(nadd(nmul(a.re, b.re), nmul(a.im, b.im)), d), ndiv(nsub(nmul(a.im, b.re), nmul(a.re, b.im)), d));
}
static cx_t tocx(cn_t a) { cx_t z = {ntod(a.re), ntod(a.im)}; return z; }

// Décimal (entier exact quand c'est possible)
static num_t dnum(double v) {
  if (v == floor(v) && fabs(v) < 1e15) return nq((int64_t)v, 1);
  return nd(v);
}
static val_t fromcx(cx_t z) {
  if (!isfinite(z.re) || !isfinite(z.im)) return verr(ERR_UNDEF);
  double m = hypot(z.re, z.im);
  if (fabs(z.re) < 1e-13 * m) z.re = 0;
  if (fabs(z.im) < 1e-13 * m) z.im = 0;
  return vcx(dnum(z.re), dnum(z.im));
}

// Fonction d'une variable réelle, exacte si possible (table de sin, atan…)
static num_t fnum(func_t f, num_t a, num_t b, int argc, int deg) {
  node_t t;
  memset(&t, 0, sizeof t);
  t.t = N_FUNC;
  t.f = f;
  t.argc = argc;
  return eval_fn(&t, a, b, deg);
}
static bool cfn(func_t f, cx_t a, cx_t b, int argc, int deg, cx_t *r) {
  node_t t;
  memset(&t, 0, sizeof t);
  t.t = N_FUNC;
  t.f = f;
  t.argc = argc;
  return cx_call(&t, a, b, deg, r);
}

static num_t half_turn(int deg) { return deg == 0 ? npi(1, 1) : nq(deg == 2 ? 200 : 180, 1); }

// Argument exact (arg(1+i) = π/4)
static num_t arg_exact(cn_t z, int deg) {
  if (zr(z.re) && zr(z.im)) return nerr(ERR_UNDEF);
  num_t h = half_turn(deg);
  if (zr(z.re)) return ntod(z.im) > 0 ? ndiv(h, nq(2, 1)) : nneg(ndiv(h, nq(2, 1)));
  num_t t = fnum(F_ATAN, ndiv(z.im, z.re), Z0(), 1, deg);
  if (ntod(z.re) < 0) t = ntod(z.im) >= 0 ? nadd(t, h) : nsub(t, h);
  return t;
}
static num_t modulus(cn_t z) {
  if (nzero(z.im)) return ntod(z.re) < 0 ? nneg(z.re) : z.re;
  return nsqrt(nadd(nmul(z.re, z.re), nmul(z.im, z.im)));
}

/* ---------- calcul ---------- */

static val_t ev(const node_t *n);

static NOINL val_t ev_text(const char *s) {
  if (s_depth > 8) return verr(ERR_UNDEF);
  node_t *n = parse(s, A);
  if (!n) return verr(ERR_SYNTAX);
  s_depth++;
  val_t v = ev(n);
  s_depth--;
  return v;
}

static const char *stored(int v) {
  if (!g_vars) return NULL;
  for (int i = 0; i < VAR_SLOTS; i++)
    if (g_vars->name[i] == 'a' + v) return g_vars->txt[i];
  return NULL;
}

static int var_index(const node_t *n) { return n->t == N_X ? 'x' - 'a' : n->idx; }

static NOINL val_t ev_var(int v) {
  for (int i = s_nb - 1; i >= 0; i--)
    if (s_bind[i].v == v) return vnum(s_bind[i].x);
  const char *t = stored(v);
  if (t) return ev_text(t);
  return verr(v == 'x' - 'a' ? ERR_X : ERR_VAR);
}

// Valeur décimale de repli (intégrales, dérivées, grandes sommes)
static NOINL val_t ev_decimal(const node_t *n) { return vnum(nfinish(nd(eval_d(n, 0, g_ans_d, s_deg)))); }

// Fraction simple ou multiple simple de π proche d'un résultat numérique
static num_t snap(double v) {
  if (!isfinite(v)) return nerr(ERR_UNDEF);
  if (fabs(v) < 1e-12) return Z0();
  for (int d = 1; d <= 12; d++) {
    double p = v * d, q = round(p);
    if (fabs(q) < 1e12 && fabs(p - q) < 1e-9 * (fabs(p) > 1 ? fabs(p) : 1)) return nq((int64_t)q, d);
  }
  for (int d = 1; d <= 12; d++) {
    double p = v * d / M_PI, q = round(p);
    if (q != 0 && fabs(q) < 1e6 && fabs(p - q) < 1e-9 * (fabs(p) > 1 ? fabs(p) : 1)) return npi((int64_t)q, d);
  }
  return nd(v);
}

static NOINL val_t spow(val_t a, val_t b);

static cn_t c_op(int op, cn_t a, cn_t b) {
  switch (op) {
    case '+': return c_add(a, b);
    case '-': return c_sub(a, b);
    case '*': return c_mul(a, b);
    case '/':
      if (czr(b)) return cn(nerr(ERR_UNDEF), Z0());
      return c_div(a, b);
    default: {
      val_t r = spow(vcx(a.re, a.im), vcx(b.re, b.im));
      return r.k == V_ERR ? cn(nerr(r.err), Z0()) : r.z;
    }
  }
}

static NOINL val_t mat_mul(val_t a, val_t b) {
  if (a.cols != b.rows) return verr(ERR_DIM);
  val_t r = varr(V_MAT, a.rows, b.cols);
  if (r.k == V_ERR) return r;
  for (int i = 0; i < a.rows; i++)
    for (int j = 0; j < b.cols; j++) {
      cn_t s = cn(Z0(), Z0());
      for (int k = 0; k < a.cols; k++) s = c_add(s, c_mul(GE(&a, i * a.cols + k), GE(&b, k * b.cols + j)));
      if (!SE(&r, i * r.cols + j, s)) return verr(ERR_MEM);
    }
  return vcheck(r);
}

static NOINL val_t copy(val_t m) {
  val_t r = varr(m.k, m.rows, m.cols);
  if (r.k == V_ERR) return r;
  memcpy(r.e, m.e, sizeof(num_t) * count(&m));
  if (m.ei) {
    r.ei = arena_alloc(A, sizeof(num_t) * count(&m));
    if (!r.ei) return verr(ERR_MEM);
    memcpy(r.ei, m.ei, sizeof(num_t) * count(&m));
  }
  return r;
}

/* Échelonnement de Gauss (coefficients dominants égaux à 1).
 * full : forme échelonnée réduite ; det : déterminant (matrice carrée) */
#define IJ(m, i, j) ((i) * (m).cols + (j))
static NOINL val_t gauss(val_t m, bool full, cn_t *det) {
  val_t r = copy(m);
  if (r.k == V_ERR) return r;
  cn_t d = cn(nq(1, 1), Z0());
  int row = 0;
  for (int c = 0; c < r.cols && row < r.rows; c++) {
    int p = -1;
    for (int i = row; i < r.rows; i++)
      if (!czr(GE(&r, IJ(r, i, c)))) { p = i; break; }
    if (p < 0) { d = cn(Z0(), Z0()); continue; }
    if (p != row) {
      for (int j = 0; j < r.cols; j++) {
        cn_t t = GE(&r, IJ(r, p, j));
        if (!SE(&r, IJ(r, p, j), GE(&r, IJ(r, row, j))) || !SE(&r, IJ(r, row, j), t)) return verr(ERR_MEM);
      }
      d = cn(nneg(d.re), nneg(d.im));
    }
    cn_t pv = GE(&r, IJ(r, row, c));
    d = c_mul(d, pv);
    for (int j = 0; j < r.cols; j++)
      if (!SE(&r, IJ(r, row, j), c_div(GE(&r, IJ(r, row, j)), pv))) return verr(ERR_MEM);
    for (int i = full ? 0 : row + 1; i < r.rows; i++) {
      cn_t f = GE(&r, IJ(r, i, c));
      if (i == row || czr(f)) continue;
      for (int j = 0; j < r.cols; j++) {
        cn_t t = c_sub(GE(&r, IJ(r, i, j)), c_mul(f, GE(&r, IJ(r, row, j))));
        if (zr(t.re)) t.re = Z0();
        if (zr(t.im)) t.im = Z0();
        if (!SE(&r, IJ(r, i, j), t)) return verr(ERR_MEM);
      }
    }
    row++;
  }
  if (row < r.rows) d = cn(Z0(), Z0());
  if (det) *det = d;
  return vcheck(r);
}

static NOINL val_t mat_inv(val_t m) {
  if (m.rows != m.cols) return verr(ERR_DIM);
  int n = m.rows;
  val_t g = varr(V_MAT, n, 2 * n);
  if (g.k == V_ERR) return g;
  for (int i = 0; i < n; i++)
    for (int j = 0; j < n; j++) {
      if (!SE(&g, IJ(g, i, j), GE(&m, IJ(m, i, j)))) return verr(ERR_MEM);
      g.e[IJ(g, i, n + j)] = nq(i == j, 1);
    }
  g = gauss(g, true, NULL);
  if (g.k == V_ERR) return g;
  for (int i = 0; i < n; i++)
    if (czr(GE(&g, IJ(g, i, i)))) return verr(ERR_UNDEF);
  val_t r = varr(V_MAT, n, n);
  if (r.k == V_ERR) return r;
  for (int i = 0; i < n; i++)
    for (int j = 0; j < n; j++)
      if (!SE(&r, IJ(r, i, j), GE(&g, IJ(g, i, n + j)))) return verr(ERR_MEM);
  return r;
}

static NOINL val_t identity(int n) {
  val_t r = varr(V_MAT, n, n);
  if (r.k == V_ERR) return r;
  for (int i = 0; i < n * n; i++) r.e[i] = nq(i % (n + 1) == 0, 1);
  return r;
}

// Opération entre listes, matrices et nombres
static NOINL val_t arr_op(int op, val_t a, val_t b) {
  bool sa = a.k == V_NUM, sb = b.k == V_NUM;
  if ((sa && !nodim(&a)) || (sb && !nodim(&b))) return verr(ERR_UNIT);
  if (a.k == V_MAT && b.k == V_MAT) {
    if (op == '*') return mat_mul(a, b);
    if (op == '/') {
      val_t i = mat_inv(b);
      return i.k == V_ERR ? i : mat_mul(a, i);
    }
    if (a.rows != b.rows || a.cols != b.cols) return verr(ERR_DIM);
  } else if (a.k == V_MAT || b.k == V_MAT) {
    // matrice et nombre : produit, ou quotient par un nombre
    if (a.k == V_LIST || b.k == V_LIST) return verr(ERR_DIM);
    if (op == '+' || op == '-' || (op == '/' && sa)) return verr(ERR_DIM);
  } else if (a.k == V_LIST && b.k == V_LIST && count(&a) != count(&b)) {
    return verr(ERR_DIM);
  }
  const val_t *shape = sa ? &b : &a;
  val_t r = varr(shape->k, shape->rows, shape->cols);
  if (r.k == V_ERR) return r;
  for (int i = 0; i < count(&r); i++)
    if (!SE(&r, i, c_op(op, sa ? a.z : GE(&a, i), sb ? b.z : GE(&b, i)))) return verr(ERR_MEM);
  return vcheck(r);
}

static NOINL val_t binop(int op, val_t a, val_t b) {
  if (a.k == V_ERR) return a;
  if (b.k == V_ERR) return b;
  if (a.k != V_NUM || b.k != V_NUM) return arr_op(op, a, b);
  val_t r;
  cn_t z;
  switch (op) {
    case '+': case '-':
      if (memcmp(a.dim, b.dim, NDIM)) return verr(ERR_UNIT);
      z = op == '+' ? c_add(a.z, b.z) : c_sub(a.z, b.z);
      r = vcx(z.re, z.im);
      if (r.k != V_ERR) memcpy(r.dim, a.dim, NDIM);
      return r;
    default:
      if (op == '/' && zr(b.z.re) && zr(b.z.im)) return verr(ERR_UNDEF);
      z = op == '*' ? c_mul(a.z, b.z) : c_div(a.z, b.z);
      r = vcx(z.re, z.im);
      if (r.k != V_ERR)
        for (int i = 0; i < NDIM; i++) r.dim[i] = a.dim[i] + (op == '*' ? b.dim[i] : -b.dim[i]);
      return r;
  }
}

// e^z exact quand cos et sin de la partie imaginaire le sont
static NOINL val_t vexp(val_t b) {
  if (b.k != V_NUM) return verr(ERR_DIM);
  if (!nodim(&b)) return verr(ERR_UNIT);
  num_t m = nzero(b.z.re) ? nq(1, 1) : nd(exp(ntod(b.z.re)));
  if (nzero(b.z.im)) return vnum(m);
  num_t c = fnum(F_COS, b.z.im, Z0(), 1, 0), s = fnum(F_SIN, b.z.im, Z0(), 1, 0);
  return vcx(nmul(m, c), nmul(m, s));
}

static NOINL val_t vpow(const node_t *n, val_t a, val_t b) {
  if (a.k == V_ERR) return a;
  if (b.k == V_ERR) return b;
  if (n->a->t == N_E) return vexp(b);
  int64_t k;
  if (a.k == V_MAT) {
    if (!plain(&b) || !nint(b.z.re, &k) || k < -64 || k > 64) return verr(ERR_DIM);
    if (a.rows != a.cols) return verr(ERR_DIM);
    val_t base = a;
    if (k < 0) {
      base = mat_inv(a);
      if (base.k == V_ERR) return base;
      k = -k;
    }
    val_t r = identity(a.rows);
    while (k && r.k != V_ERR) {
      if (k & 1) r = mat_mul(r, base);
      k >>= 1;
      if (k) base = mat_mul(base, base);
      if (base.k == V_ERR) return base;
    }
    return r;
  }
  if (a.k == V_LIST || b.k == V_LIST) return arr_op('^', a, b);
  return spow(a, b);
}

// Puissance de deux nombres (exacte quand c'est possible)
static NOINL val_t spow(val_t a, val_t b) {
  int64_t k;
  if (a.k != V_NUM || b.k != V_NUM) return verr(ERR_DIM);
  if (!nodim(&b)) return verr(ERR_UNIT);
  if (!nodim(&a)) {  // unité à une puissance entière
    if (!isreal(&b) || !nint(b.z.re, &k) || k < -9 || k > 9) return verr(ERR_UNIT);
    val_t r = spow((val_t){.k = V_NUM, .z = a.z}, b);
    if (r.k != V_ERR)
      for (int i = 0; i < NDIM; i++) r.dim[i] = (int8_t)(a.dim[i] * k);
    return r;
  }
  if (isreal(&a) && isreal(&b)) {
    num_t r = npow(a.z.re, b.z.re);
    if (r.k != NK_ERR || r.err != ERR_NONREAL) return vnum(r);
    s_cplx = true;
    if (b.z.re.k == NK_Q && b.z.re.n == 1 && b.z.re.d == 2) return vcx(Z0(), nsqrt(nneg(a.z.re)));
  } else if (isreal(&b) && nint(b.z.re, &k) && k >= -64 && k <= 64) {
    cn_t p = cn(nq(1, 1), Z0()), x = a.z;
    int64_t m = k < 0 ? -k : k;
    while (m) {
      if (m & 1) p = c_mul(p, x);
      m >>= 1;
      if (m) x = c_mul(x, x);
    }
    if (k < 0) {
      if (zr(p.re) && zr(p.im)) return verr(ERR_UNDEF);
      p = c_div(cn(nq(1, 1), Z0()), p);
    }
    return vcx(p.re, p.im);
  }
  cx_t r;
  if (!cx_power(tocx(a.z), tocx(b.z), &r)) return verr(ERR_UNDEF);
  return fromcx(r);
}

static NOINL val_t vsqrt(val_t a) {
  if (a.k == V_ERR) return a;
  if (a.k == V_LIST) {
    val_t r = copy(a);
    for (int i = 0; r.k != V_ERR && i < count(&r); i++) {
      cn_t z = GE(&a, i);
      val_t t = vsqrt(vcx(z.re, z.im));
      if (t.k == V_ERR) return t;
      if (!SE(&r, i, t.z)) return verr(ERR_MEM);
    }
    return vcheck(r);
  }
  if (a.k != V_NUM) return verr(ERR_DIM);
  int8_t d[NDIM];
  for (int i = 0; i < NDIM; i++) {
    if (a.dim[i] % 2) return verr(ERR_UNIT);
    d[i] = a.dim[i] / 2;
  }
  val_t r;
  if (isreal(&a)) {
    if (ntod(a.z.re) >= 0) r = vnum(nsqrt(a.z.re));
    else {
      s_cplx = true;
      r = vcx(Z0(), nsqrt(nneg(a.z.re)));
    }
  } else {
    r = fromcx(cx_sqrt(tocx(a.z)));
  }
  if (r.k != V_ERR) memcpy(r.dim, d, NDIM);
  return r;
}

// Liste triée (valeurs croissantes)
static NOINL val_t sorted(val_t l) {
  if (!arr_real(&l)) return verr(ERR_NONREAL);
  val_t r = copy(l);
  if (r.k == V_ERR) return r;
  r.k = V_LIST;
  r.rows = 1;
  r.cols = count(&l);
  r.ei = NULL;
  for (int i = 1; i < r.cols; i++) {
    num_t t = r.e[i];
    int j = i - 1;
    while (j >= 0 && ntod(r.e[j]) > ntod(t)) { r.e[j + 1] = r.e[j]; j--; }
    r.e[j + 1] = t;
  }
  return r;
}

static cn_t list_sum(val_t l, bool prod) {
  cn_t s = cn(nq(prod ? 1 : 0, 1), Z0());
  for (int i = 0; i < count(&l); i++) s = prod ? c_mul(s, GE(&l, i)) : c_add(s, GE(&l, i));
  return s;
}
static val_t vz(cn_t z) { return vcx(z.re, z.im); }

static num_t variance(val_t l) {
  if (!arr_real(&l)) return nerr(ERR_NONREAL);
  int n = count(&l);
  num_t m = ndiv(list_sum(l, false).re, nq(n, 1)), s = Z0();
  for (int i = 0; i < n; i++) {
    num_t d = nsub(l.e[i], m);
    s = nadd(s, nmul(d, d));
  }
  return ndiv(s, nq(n, 1));
}

// Fonction de listes et de matrices
static NOINL val_t list_fn(const node_t *n, val_t a) {
  if (a.k == V_ERR) return a;
  cn_t d;
  switch (n->f) {
    case F_DIM:
      if (a.k == V_LIST) return vnum(nq(a.cols, 1));
      if (a.k == V_MAT) {
        val_t r = varr(V_MAT, 1, 2);
        if (r.k == V_ERR) return r;
        r.e[0] = nq(a.rows, 1);
        r.e[1] = nq(a.cols, 1);
        return r;
      }
      return verr(ERR_DIM);
    case F_IDENT: {
      int64_t k;
      if (!plain(&a) || !nint(a.z.re, &k) || k < 1 || k > 10) return verr(ERR_DOMAIN);
      return identity((int)k);
    }
    default: break;
  }
  if (n->f >= F_DET && n->f <= F_RREF) {
    if (a.k != V_MAT) return verr(ERR_DIM);
    switch (n->f) {
      case F_DET:
        if (a.rows != a.cols) return verr(ERR_DIM);
        if (a.rows == 1) return vz(GE(&a, 0));
        if (a.rows == 2) return vz(c_sub(c_mul(GE(&a, 0), GE(&a, 3)), c_mul(GE(&a, 1), GE(&a, 2))));
        {
          val_t g = gauss(a, false, &d);
          return g.k == V_ERR ? g : vz(d);
        }
      case F_INV: return mat_inv(a);
      case F_TRANS: {
        val_t r = varr(V_MAT, a.cols, a.rows);
        if (r.k == V_ERR) return r;
        for (int i = 0; i < a.rows; i++)
          for (int j = 0; j < a.cols; j++)
            if (!SE(&r, IJ(r, j, i), GE(&a, IJ(a, i, j)))) return verr(ERR_MEM);
        return r;
      }
      case F_TRACE: {
        if (a.rows != a.cols) return verr(ERR_DIM);
        cn_t s = cn(Z0(), Z0());
        for (int i = 0; i < a.rows; i++) s = c_add(s, GE(&a, IJ(a, i, i)));
        return vz(s);
      }
      case F_REF: return gauss(a, false, NULL);
      default: return gauss(a, true, NULL);
    }
  }
  // listes
  if (a.k != V_LIST) return verr(ERR_DIM);
  int c = count(&a);
  val_t s;
  switch (n->f) {
    case F_SUM: return vz(list_sum(a, false));
    case F_PROD: return vz(list_sum(a, true));
    case F_MEAN: return vz(c_div(list_sum(a, false), cn(nq(c, 1), Z0())));
    case F_VARIANCE: return vnum(variance(a));
    case F_STDDEV: return vnum(nsqrt(variance(a)));
    case F_SORT: return sorted(a);
    case F_MIN: case F_MAX: case F_MED:
      s = sorted(a);
      if (s.k == V_ERR) return s;
      if (n->f == F_MIN) return vnum(s.e[0]);
      if (n->f == F_MAX) return vnum(s.e[c - 1]);
      if (c % 2) return vnum(s.e[c / 2]);
      return vnum(ndiv(nadd(s.e[c / 2 - 1], s.e[c / 2]), nq(2, 1)));
    default: return verr(ERR_DIM);
  }
}

// Somme ou produit pour k allant de a à b (exact jusqu'à 500 termes)
static NOINL val_t sum_prod(const node_t *n) {
  val_t lo = ev(arg3(n)), hi = ev(arg4(n));
  if (lo.k == V_ERR) return lo;
  if (hi.k == V_ERR) return hi;
  int64_t a, b;
  if (!plain(&lo) || !plain(&hi) || !nint(lo.z.re, &a) || !nint(hi.z.re, &b)) return verr(ERR_DOMAIN);
  bool prod = n->f == F_PROD;
  if (b < a) return vnum(nq(prod ? 1 : 0, 1));
  if (b - a > 500 || s_nb >= 6) return ev_decimal(n);
  int v = var_index(n->b);
  size_t mark = A->used;
  val_t acc = vnum(nq(prod ? 1 : 0, 1));
  s_bind[s_nb].v = v;
  s_nb++;
  uint32_t set = g_var_set;
  double old = g_var_d[v];
  g_var_set |= 1u << v;
  for (int64_t k = a; k <= b && acc.k != V_ERR; k++) {
    s_bind[s_nb - 1].x = nq(k, 1);
    g_var_d[v] = (double)k;
    val_t t = ev(n->a);
    acc = binop(prod ? '*' : '+', acc, t);
    // la mémoire des termes peut être réutilisée (seul le total compte)
    if (acc.k == V_NUM) A->used = mark;
  }
  s_nb--;
  g_var_set = set;
  g_var_d[v] = old;
  return acc;
}

// Fonction réelle ou complexe d'un nombre
static NOINL val_t scalar_fn(const node_t *n, val_t a, val_t b) {
  int argc = n->argc;
  func_t f = n->f;
  if (f == F_ABS) {
    val_t r = vnum(modulus(a.z));
    if (r.k != V_ERR) memcpy(r.dim, a.dim, NDIM);
    return r;
  }
  if (!nodim(&a) || (argc > 1 && !nodim(&b))) return verr(ERR_UNIT);
  switch (f) {
    case F_RE: return vnum(a.z.re);
    case F_IM: return vnum(a.z.im);
    case F_CONJ: return vcx(a.z.re, nneg(a.z.im));
    case F_ARG: return vnum(arg_exact(a.z, s_deg));
    default: break;
  }
  if (isreal(&a) && (argc < 2 || isreal(&b))) {
    num_t r = fnum(f, a.z.re, argc > 1 ? b.z.re : Z0(), argc, s_deg);
    if (r.k != NK_ERR) return vnum(r);
    if (r.err != ERR_NONREAL && r.err != ERR_DOMAIN) return verr(r.err);
    if (f != F_LN && f != F_LOG && f != F_ASIN && f != F_ACOS && f != F_ROOT && f != F_ATAN) return verr(r.err);
    s_cplx = true;
    // ln(−x) = ln(x) + iπ
    if (f == F_LN && ntod(a.z.re) < 0) return vcx(fnum(F_LN, nneg(a.z.re), Z0(), 1, 0), npi(1, 1));
  }
  cx_t r;
  if (!cfn(f, tocx(a.z), tocx(b.z), argc, s_deg, &r)) return verr(ERR_UNDEF);
  return fromcx(r);
}

// Intégrale, dérivée, somme, produit et suite (variable liée)
static NOINL val_t ev_analysis(const node_t *n) {
  func_t f = n->f;
  // fonctions dont un argument est une variable liée
  if (f == F_INT || f == F_DIFF) {
    val_t lo = ev(arg3(n));
    if (lo.k == V_ERR) return lo;
    if (!plain(&lo)) return verr(ERR_DOMAIN);
    int v = var_index(n->b);
    double r;
    if (f == F_DIFF) {
      r = num_diff(n->a, v, ntod(lo.z.re), s_deg);
    } else {
      val_t hi = ev(arg4(n));
      if (hi.k == V_ERR) return hi;
      if (!plain(&hi)) return verr(ERR_DOMAIN);
      r = num_integrate(n->a, v, ntod(lo.z.re), ntod(hi.z.re), s_deg);
    }
    return vnum(snap(r));
  }
  if ((f == F_SUM || f == F_PROD) && n->argc == 4) return sum_prod(n);
  if (f == F_SEQUENCE) {
    val_t c = ev(arg3(n));
    if (c.k == V_ERR) return c;
    int64_t k;
    if (!plain(&c) || !nint(c.z.re, &k) || k < 1 || k > MAXEL || s_nb >= 6) return verr(ERR_DOMAIN);
    val_t r = varr(V_LIST, 1, (int)k);
    if (r.k == V_ERR) return r;
    int v = var_index(n->b);
    s_bind[s_nb++].v = v;
    for (int i = 0; i < k && r.k != V_ERR; i++) {
      s_bind[s_nb - 1].x = nq(i + 1, 1);
      val_t t = ev(n->a);
      if (t.k == V_ERR) r = t;
      else if (t.k != V_NUM || !nodim(&t)) r = verr(ERR_DIM);
      else if (!SE(&r, i, t.z)) r = verr(ERR_MEM);
    }
    s_nb--;
    return r;
  }
  return verr(ERR_SYNTAX);
}

// Fonction appliquée à des arguments déjà calculés
static NOINL val_t apply_fn(const node_t *n, const val_t *pa, const val_t *pb) {
  func_t f = n->f;
  const val_t a = *pa, b = *pb;
  if ((f >= F_DET && f <= F_SEQUENCE) || ((f == F_SUM || f == F_PROD) && n->argc == 1)) return list_fn(n, a);
  if (a.k == V_LIST && n->argc == 1) {  // fonction appliquée à chaque élément
    val_t r = copy(a);
    for (int i = 0; r.k != V_ERR && i < count(&r); i++) {
      val_t t = scalar_fn(n, vz(GE(&a, i)), b);
      if (t.k == V_ERR) return t;
      if (!nodim(&t)) return verr(ERR_UNIT);
      if (!SE(&r, i, t.z)) return verr(ERR_MEM);
    }
    return vcheck(r);
  }
  if (a.k != V_NUM || b.k != V_NUM) return verr(ERR_DIM);
  return scalar_fn(n, a, b);
}

static NOINL val_t ev_func(const node_t *n) {
  func_t f = n->f;
  if (f == F_INT || f == F_DIFF || f == F_SEQUENCE || ((f == F_SUM || f == F_PROD) && n->argc == 4)) return ev_analysis(n);
  val_t a = ev(n->a);
  if (a.k == V_ERR) return a;
  val_t b = vnum(Z0());
  if (n->argc > 1) {
    b = ev(n->b);
    if (b.k == V_ERR) return b;
  }
  return apply_fn(n, &a, &b);
}

static NOINL val_t ev_array(const node_t *n) {
  bool mat = n->t == N_MAT;
  int rows = mat ? n->argc : 1, cols = mat ? n->idx : n->argc;
  if (cols == 0) return verr(ERR_DIM);
  val_t r = varr(mat ? V_MAT : V_LIST, rows, cols);
  if (r.k == V_ERR) return r;
  int i = 0;
  for (const node_t *row = mat ? n->a : n; row; row = mat ? row->next : NULL)
    for (const node_t *c = row->a; c; c = c->next) {
      val_t v = ev(c);
      if (v.k == V_ERR) return v;
      if (v.k != V_NUM) return verr(ERR_DIM);
      if (!nodim(&v)) return verr(ERR_UNIT);
      if (i < rows * cols && !SE(&r, i++, v.z)) return verr(ERR_MEM);
    }
  return r;
}

static NOINL val_t neg(val_t a) {
  if (a.k == V_ERR) return a;
  if (a.k == V_NUM) {
    val_t r = vcx(nneg(a.z.re), nneg(a.z.im));
    if (r.k != V_ERR) memcpy(r.dim, a.dim, NDIM);
    return r;
  }
  return arr_op('*', vnum(nq(-1, 1)), a);
}

/* Suite d'additions (ou de multiplications) : calculée de gauche à droite
 * sans descendre d'un niveau par terme (1+2+…+100 ne remplit pas la pile). */
static NOINL val_t ev_bin(const node_t *n) {
  static const char OPS[] = {[N_ADD] = '+', [N_SUB] = '-', [N_MUL] = '*', [N_DIV] = '/'};
  bool add = n->t == N_ADD || n->t == N_SUB;
  const node_t *chain[32];
  int k = 0;
  const node_t *p = n;
  while (k < 32 && (add ? p->t == N_ADD || p->t == N_SUB : p->t == N_MUL || p->t == N_DIV)) {
    chain[k++] = p;
    p = p->a;
  }
  val_t acc = ev(p);
  while (k-- > 0 && acc.k != V_ERR) acc = binop(OPS[chain[k]->t], acc, ev(chain[k]->b));
  return acc;
}

static NOINL val_t ev_pow(const node_t *n) {
  val_t base = n->a->t == N_E ? vnum(Z0()) : ev(n->a);
  if (base.k == V_ERR) return base;
  return vpow(n, base, ev(n->b));
}

static NOINL val_t ev_leaf(const node_t *n) {
  val_t r;
  switch (n->t) {
    case N_NUM: return vnum(n->v);
    case N_PI: return vnum(npi(1, 1));
    case N_E: return vnum(nd(M_E));
    case N_I: return vcx(Z0(), nq(1, 1));
    case N_ANS: return s_ans ? ev_text(s_ans) : vnum(Z0());
    case N_X: case N_VAR: return ev_var(var_index(n));
    case N_UNIT: {
      const unit_t *u = &UNITS[n->idx];
      r = vnum(u->d ? nq(u->n, u->d) : nd(u->f));
      if (r.k != V_ERR) memcpy(r.dim, u->dim, NDIM);
      return r;
    }
    default: return verr(ERR_SYNTAX);
  }
}

static NOINL val_t ev_unary(const node_t *n) {
  val_t a = ev(n->a);
  if (a.k == V_ERR) return a;
  if (n->t == N_NEG) return neg(a);
  if (n->t == N_SQRT) return vsqrt(a);
  if (!plain(&a)) return verr(ERR_DOMAIN);
  return vnum(nfact(a.z.re));
}

// Calcul d'un nœud (la pile de chaque niveau doit rester petite)
static val_t ev(const node_t *n) {
  if (!n) return verr(ERR_SYNTAX);
  if (++s_depth > MAXDEPTH) { s_depth--; return verr(ERR_MEM); }
  val_t r;
  switch (n->t) {
    case N_ADD: case N_SUB: case N_MUL: case N_DIV: r = ev_bin(n); break;
    case N_POW: r = ev_pow(n); break;
    case N_FUNC: r = ev_func(n); break;
    case N_LIST: case N_MAT: r = ev_array(n); break;
    case N_NEG: case N_SQRT: case N_FACT: r = ev_unary(n); break;
    default: r = ev_leaf(n);
  }
  s_depth--;
  return r;
}

/* ---------- écriture des résultats ---------- */

typedef struct { char *p; int n, max; bool over; } sb_t;
static void put(sb_t *s, const char *t) {
  int l = (int)strlen(t);
  if (s->n + l >= s->max) { s->over = true; return; }
  memcpy(s->p + s->n, t, l + 1);
  s->n += l;
}

enum { M_EXACT, M_DEC, M_FULL };

// Nombre réel : exact, décimal (selon les Paramètres) ou décimal à 15 chiffres
static void ntext(num_t v, int mode, char *o, int max) {
  if (mode == M_EXACT && v.k != NK_D) num_linear(v, o, max);
  else if (mode == M_FULL && v.k != NK_D) num_linear(v, o, max);
  else if (mode == M_FULL) fmt_double(ntod(v), o, 15);
  else fmt_result(ntod(v), o);
}

// Écriture décimale exacte (dénominateur 2^a·5^b)
static bool dec_exact(num_t v) {
  if (v.k == NK_D) return true;
  if (v.k != NK_Q) return false;
  int64_t d = v.d;
  while (d % 2 == 0) d /= 2;
  while (d % 5 == 0) d /= 5;
  return d == 1;
}

// Coefficient de i : « 3 » → « 3i », « √(2)/2 » → « √(2)i/2 », « -1 » → « -i »
static void put_imag(sb_t *s, const char *b) {
  if (!strcmp(b, "1")) { put(s, "i"); return; }
  if (!strcmp(b, "-1")) { put(s, "-i"); return; }
  const char *sl = strchr(b, '/');
  if (!sl) {
    put(s, b);
    put(s, "i");
    return;
  }
  char head[48];
  int l = (int)(sl - b);
  if (l >= (int)sizeof head) l = sizeof head - 1;
  memcpy(head, b, l);
  head[l] = 0;
  if (!strcmp(head, "1")) head[0] = 0;
  else if (!strcmp(head, "-1")) head[1] = 0;
  put(s, head);
  put(s, "i");
  put(s, sl);
}

static bool needs_paren(const char *t) {
  for (int i = 1; t[i]; i++)
    if (t[i] == '+' || t[i] == '-' || t[i] == '/') return true;
  return false;
}

static void put_cx(sb_t *s, cn_t z, int mode) {
  char a[48], b[48];
  if (nzero(z.im)) {
    ntext(z.re, mode, a, sizeof a);
    put(s, a);
    return;
  }
  if (mode != M_FULL && g_settings.complex == CPLX_EXP) {
    num_t r = modulus(z), t = arg_exact(z, 0);
    ntext(r, mode, a, sizeof a);
    ntext(t, mode, b, sizeof b);
    if (strcmp(a, "1")) {
      if (needs_paren(a)) { put(s, "("); put(s, a); put(s, ")"); }
      else put(s, a);
    }
    put(s, "e^(");
    put_imag(s, b);
    put(s, ")");
    return;
  }
  ntext(z.im, mode, b, sizeof b);
  if (!nzero(z.re)) {
    ntext(z.re, mode, a, sizeof a);
    put(s, a);
    if (b[0] != '-') put(s, "+");
  }
  put_imag(s, b);
}

static void put_array(sb_t *s, const val_t *v, int mode) {
  bool mat = v->k == V_MAT;
  put(s, mat ? "[" : "{");
  for (int i = 0; i < v->rows; i++) {
    if (mat) put(s, "[");
    for (int j = 0; j < v->cols; j++) {
      if (j) put(s, ",");
      put_cx(s, GE(v, IJ(*v, i, j)), mode);
    }
    if (mat) put(s, "]");
  }
  put(s, mat ? "]" : "}");
}

static const char *const BASE_UNITS[NDIM] = {"m", "kg", "s", "A", "K", "mol", "cd"};

// Unité d'un résultat : nom d'une unité dérivée (N, J, W…) ou unités de base
static void put_unit(sb_t *s, const int8_t *dim) {
  int u = unit_named_si(dim);
  if (u >= 0) {
    put(s, "_");
    put(s, UNITS[u].name);
    return;
  }
  for (int i = 0; i < NDIM; i++) {
    if (!dim[i]) continue;
    char b[16];
    if (dim[i] == 1) snprintf(b, sizeof b, "_%s", BASE_UNITS[i]);
    else snprintf(b, sizeof b, "_%s^%d", BASE_UNITS[i], dim[i]);
    put(s, b);
  }
}

static void format(const val_t *v, const char *target, vres_t *r) {
  sb_t o = {r->out, 0, OUT_MAX, false}, d = {r->alt, 0, ALT_MAX, false}, f = {r->ans, 0, OUT_MAX, false};
  r->out[0] = r->alt[0] = r->ans[0] = 0;
  char tb[24];
  val_t sc;
  if (v->k == V_NUM && !target && !nodim(v) && isreal(v)) {
    // unité choisie automatiquement (1500 J → 1,5 kJ)
    int u = unit_best(v->dim, ntod(v->z.re));
    if (u >= 0) {
      const unit_t *U = &UNITS[u];
      sc = *v;
      sc.z.re = nfinish(ndiv(v->z.re, U->d ? nq(U->n, U->d) : nd(U->f)));
      if (sc.z.re.k != NK_ERR) {
        snprintf(tb, sizeof tb, "_%s", U->name);
        target = tb;
        v = &sc;
      }
    }
  }
  if (v->k == V_NUM && (target || !nodim(v))) {
    // grandeur avec une unité : écriture décimale
    char b[48];
    ntext(v->z.re, M_DEC, b, sizeof b);
    put(&o, b);
    if (v->z.re.k == NK_Q && v->z.re.d == 1) num_linear(v->z.re, b, sizeof b);
    else fmt_double(ntod(v->z.re), b, 15);
    put(&f, b);
    if (target) {
      put(&o, target);
      put(&f, target);
    } else {
      put_unit(&o, v->dim);
      put_unit(&f, v->dim);
    }
    if (o.over) r->err = ERR_BIG;
    return;
  }
  bool exact = true;  // toutes les valeurs s'écrivent exactement en décimal
  if (v->k == V_NUM) {
    put_cx(&o, v->z, M_EXACT);
    put_cx(&d, v->z, M_DEC);
    put_cx(&f, v->z, M_FULL);
    exact = dec_exact(v->z.re) && dec_exact(v->z.im);
    r->cplx = !nzero(v->z.im);
    if (r->cplx && g_settings.complex == CPLX_EXP) exact = false;  // module et argument rarement décimaux
  } else {
    put_array(&o, v, M_EXACT);
    put_array(&d, v, M_DEC);
    put_array(&f, v, M_FULL);
    for (int i = 0; i < count(v); i++) {
      cn_t z = GE(v, i);
      exact = exact && dec_exact(z.re) && dec_exact(z.im);
      if (!nzero(z.im)) r->cplx = true;
    }
    if (r->cplx && g_settings.complex == CPLX_EXP) exact = false;
  }
  if (o.over) {  // trop long en exact : écriture décimale
    if (d.over) { r->err = ERR_BIG; return; }
    strcpy(r->out, r->alt);
    r->alt[0] = 0;
    if (f.over) strcpy(r->ans, r->out);
    return;
  }
  if (f.over) strcpy(r->ans, r->out);
  r->approx = !exact;
  if (d.over || !strcmp(r->out, r->alt)) r->alt[0] = 0;
  // entier en écriture décimale : rien à ajouter
  if (v->k == V_NUM && nzero(v->z.im) && v->z.re.k == NK_Q && v->z.re.d == 1 && !strchr(r->alt, 0xE1)) r->alt[0] = 0;
}

static bool uses_ans(const node_t *n) {
  if (!n) return false;
  return n->t == N_ANS || uses_ans(n->a) || uses_ans(n->b) || uses_ans(n->next);
}

// L'expression ne contient que des unités (cible d'une conversion)
static bool unit_expr(const node_t *n) {
  if (!n) return false;
  switch (n->t) {
    case N_UNIT: return true;
    case N_MUL: case N_DIV: return unit_expr(n->a) && unit_expr(n->b);
    case N_POW: return unit_expr(n->a) && n->b->t == N_NUM;
    default: return false;
  }
}

// Variables mémorisées, pour le calcul décimal (intégrales, dérivées)
static void prebind(void) {
  g_var_set = 0;
  if (!g_vars) return;
  for (int i = 0; i < VAR_SLOTS; i++) {
    char c = g_vars->name[i];
    if (c < 'a' || c > 'z') continue;
    size_t mark = A->used;
    val_t v = ev_text(g_vars->txt[i]);
    if (plain(&v)) {
      g_var_set |= 1u << (c - 'a');
      g_var_d[c - 'a'] = ntod(v.z.re);
    }
    A->used = mark;
  }
}

static void store(int v, const char *txt) {
  if (!g_vars) return;
  int slot = -1;
  for (int i = 0; i < VAR_SLOTS && slot < 0; i++)
    if (g_vars->name[i] == 'a' + v) slot = i;
  for (int i = 0; i < VAR_SLOTS && slot < 0; i++)
    if (!g_vars->name[i]) slot = i;
  if (slot < 0) {  // plus de place : la plus ancienne est remplacée
    memmove(g_vars->name, g_vars->name + 1, VAR_SLOTS - 1);
    memmove(g_vars->txt[0], g_vars->txt[1], (size_t)VAR_LEN * (VAR_SLOTS - 1));
    slot = VAR_SLOTS - 1;
  }
  g_vars->name[slot] = (char)('a' + v);
  strncpy(g_vars->txt[slot], txt, VAR_LEN - 1);
  g_vars->txt[slot][VAR_LEN - 1] = 0;
}

void val_compute(const char *src, const char *ans, vres_t *r) {
  memset(r, 0, sizeof *r);
  arena_t ar = {g_work.c, WORK_SIZE, 0};
  A = &ar;
  s_deg = g_settings.angle;
  s_ans = ans && ans[0] ? ans : NULL;
  s_depth = 0;
  s_nb = 0;
  s_cplx = false;
  node_t *n = parse(src, &ar);
  if (!n) { r->err = ERR_SYNTAX; return; }
  prebind();
  g_ans_d = 0;
  if (s_ans) {
    size_t mark = ar.used;
    val_t a = ev_text(s_ans);
    if (plain(&a)) g_ans_d = ntod(a.z.re);
    ar.used = mark;
  }
  const node_t *e = n;
  const char *target = NULL;
  int var = -1;
  if (n->t == N_CONV) {
    e = n->a;
    if (n->b->t == N_VAR || n->b->t == N_X) var = var_index(n->b);
    else if (unit_expr(n->b)) {
      target = strstr(src, "\xe2\x86\x92") + 3;
      while (*target == ' ') target++;
    } else {
      r->err = ERR_SYNTAX;
      goto done;
    }
  }
  val_t v = ev(e);
  if (v.k == V_ERR) { r->err = v.err; goto done; }
  if (target) {
    val_t t = ev(n->b);
    if (t.k == V_ERR) { r->err = t.err; goto done; }
    if (v.k != V_NUM || !isreal(&v) || memcmp(v.dim, t.dim, NDIM)) { r->err = ERR_UNIT; goto done; }
    v.z.re = ndiv(v.z.re, t.z.re);
    if (v.z.re.k == NK_ERR) { r->err = v.z.re.err; goto done; }
  }
  // forme « Réel » : un résultat non réel n'est accepté que si la saisie contient i
  if (s_cplx && g_settings.complex == CPLX_REAL && !uses_i(n) && !(s_ans && strchr(s_ans, 'i') && uses_ans(n))) {
    r->err = ERR_NONREAL;
    goto done;
  }
  format(&v, target, r);
  if (r->err == ERR_NONE && var >= 0) {
    store(var, r->ans);
    r->stored = true;
  }
done:
  g_var_set = 0;
  g_ans_d = 0;
}
