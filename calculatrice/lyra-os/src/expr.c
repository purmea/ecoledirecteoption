#include "compat.h"
#include "expr.h"
#include "unites.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif
// Demi-tour dans l'unité d'angle : 180 degrés ou 200 grades
#define HALF(u) ((u) == 2 ? 200 : 180)

const char *const FUNC_NAMES[F_COUNT] = {
    "sin", "cos", "tan", "asin", "acos", "atan", "sinh", "cosh", "tanh",
    "ln", "log", "exp", "abs", "root", "floor", "ceil", "round",
    "binomial", "permute", "gcd", "lcm", "arg", "re", "im", "conj",
    "diff", "int", "sum", "product",
    "det", "inverse", "transpose", "trace", "dim", "identity", "ref", "rref",
    "mean", "med", "min", "max", "sort", "stddev", "var", "sequence",
    "rem", "quo"};

void *arena_alloc(arena_t *ar, size_t n) {
  n = (n + 7) & ~(size_t)7;
  if (ar->used + n > ar->size) return NULL;
  void *p = ar->buf + ar->used;
  ar->used += n;
  memset(p, 0, n);
  return p;
}

/* ---------- analyse lexicale ---------- */

typedef enum { T_END, T_NUM, T_FUNC, T_SQRT, T_PI, T_E, T_X, T_ANS, T_SEQ, T_I, T_VAR, T_UNIT, T_OP, T_ERR } ttype_t;

bool g_expr_seq = false;
double (*g_seq_eval)(int which, double index) = NULL;

typedef struct {
  const char *s;
  int pos;
  ttype_t t;
  int start, len;  // T_NUM
  int base;        // T_NUM : 10, 2 (0b…) ou 16 (0x…)
  int op;          // T_OP ; T_VAR : lettre ; T_UNIT : indice de l'unité
  func_t f;        // T_FUNC
} lexer_t;

typedef struct {
  const char *name;
  ttype_t t;
  func_t f;
} word_t;

static const word_t WORDS[] = {
    {"diff", T_FUNC, F_DIFF}, {"int", T_FUNC, F_INT}, {"sum", T_FUNC, F_SUM},
    {"product", T_FUNC, F_PROD}, {"prod", T_FUNC, F_PROD},
    {"det", T_FUNC, F_DET}, {"inverse", T_FUNC, F_INV}, {"transpose", T_FUNC, F_TRANS},
    {"trace", T_FUNC, F_TRACE}, {"dim", T_FUNC, F_DIM}, {"identity", T_FUNC, F_IDENT},
    {"rref", T_FUNC, F_RREF}, {"ref", T_FUNC, F_REF},
    {"mean", T_FUNC, F_MEAN}, {"med", T_FUNC, F_MED}, {"min", T_FUNC, F_MIN},
    {"max", T_FUNC, F_MAX}, {"sort", T_FUNC, F_SORT}, {"stddev", T_FUNC, F_STDDEV},
    {"var", T_FUNC, F_VARIANCE}, {"sequence", T_FUNC, F_SEQUENCE},
    {"rem", T_FUNC, F_REM}, {"quo", T_FUNC, F_QUO},
    {"arcsin", T_FUNC, F_ASIN}, {"arccos", T_FUNC, F_ACOS}, {"arctan", T_FUNC, F_ATAN},
    {"binomial", T_FUNC, F_BINOMIAL}, {"permute", T_FUNC, F_PERMUTE},
    {"floor", T_FUNC, F_FLOOR}, {"round", T_FUNC, F_ROUND},
    {"sinh", T_FUNC, F_SINH}, {"cosh", T_FUNC, F_COSH}, {"tanh", T_FUNC, F_TANH},
    {"asin", T_FUNC, F_ASIN}, {"acos", T_FUNC, F_ACOS}, {"atan", T_FUNC, F_ATAN},
    {"sqrt", T_SQRT, 0}, {"root", T_FUNC, F_ROOT}, {"ceil", T_FUNC, F_CEIL},
    {"sin", T_FUNC, F_SIN}, {"cos", T_FUNC, F_COS}, {"tan", T_FUNC, F_TAN},
    {"log", T_FUNC, F_LOG}, {"exp", T_FUNC, F_EXP}, {"abs", T_FUNC, F_ABS},
    {"gcd", T_FUNC, F_GCD}, {"lcm", T_FUNC, F_LCM}, {"ans", T_ANS, 0},
    {"arg", T_FUNC, F_ARG}, {"conj", T_FUNC, F_CONJ}, {"re", T_FUNC, F_RE}, {"im", T_FUNC, F_IM},
    {"ln", T_FUNC, F_LN}, {"pi", T_PI, 0}, {"x", T_X, 0}, {"e", T_E, 0}, {"i", T_I, 0},
};

static bool isdig(char c) { return c >= '0' && c <= '9'; }
static bool isalpha_(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static bool starts(const char *p, const char *w) { return strncmp(p, w, strlen(w)) == 0; }

static int hexval(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static void lex(lexer_t *L) {
  const char *s = L->s;
  while (s[L->pos] == ' ') L->pos++;
  const char *p = s + L->pos;
  if (!*p) { L->t = T_END; return; }
  L->base = 10;
  // entiers en binaire (0b101) ou en hexadécimal (0x1F)
  if (p[0] == '0' && (p[1] == 'b' || p[1] == 'x') && hexval(p[2]) >= 0 && (p[1] == 'x' || p[2] <= '1')) {
    int b = p[1] == 'b' ? 2 : 16, i = 2;
    while (hexval(p[i]) >= 0 && hexval(p[i]) < b) i++;
    L->t = T_NUM;
    L->base = b;
    L->start = L->pos;
    L->len = i;
    L->pos += i;
    return;
  }
  // unité : « _ » suivi de son nom (_km, _s, _µm, _Ω…)
  if (*p == '_') {
    int i = 1;
    while (isalpha_(p[i]) || starts(p + i, "\xc2\xb5") || starts(p + i, "\xce\xa9")) i += isalpha_(p[i]) ? 1 : 2;
    int u = unit_find(p + 1, i - 1);
    if (u < 0) { L->t = T_ERR; return; }
    L->t = T_UNIT;
    L->op = u;
    L->pos += i;
    return;
  }
  if (isdig(*p) || (*p == '.' && isdig(p[1])) || starts(p, "\xe1\xb4\x87")) {
    int i = 0;
    while (isdig(p[i]) || p[i] == '.') i++;
    if (starts(p + i, "\xe1\xb4\x87")) {  // ᴇ
      i += 3;
      if (p[i] == '-' || p[i] == '+') i++;
      else if (starts(p + i, "\xe2\x88\x92")) i += 3;
      if (!isdig(p[i])) { L->t = T_ERR; return; }
      while (isdig(p[i])) i++;
    }
    L->t = T_NUM;
    L->start = L->pos;
    L->len = i;
    L->pos += i;
    return;
  }
  if (isalpha_(*p)) {
    for (size_t k = 0; k < sizeof(WORDS) / sizeof(WORDS[0]); k++) {
      if (starts(p, WORDS[k].name)) {
        L->t = WORDS[k].t;
        L->f = WORDS[k].f;
        L->pos += strlen(WORDS[k].name);
        return;
      }
    }
    if (g_expr_seq && (*p == 'n' || *p == 'u' || *p == 'v' || *p == 'w')) {
      L->t = *p == 'n' ? T_X : T_SEQ;
      L->op = *p == 'n' ? 0 : *p - 'u';
      L->pos++;
      return;
    }
    if (*p >= 'a' && *p <= 'z') {  // variable d'une lettre
      L->t = T_VAR;
      L->op = *p - 'a';
      L->pos++;
      return;
    }
    L->t = T_ERR;
    return;
  }
  struct { const char *u; int op; ttype_t t; } SYM[] = {
      {"\xc3\x97", '*', T_OP}, {"\xc3\xb7", '/', T_OP}, {"\xe2\x88\x92", '-', T_OP},
      {"\xe2\x88\x9a", 0, T_SQRT}, {"\xcf\x80", 0, T_PI}, {"\xc2\xb2", '2', T_OP},
      {"\xe2\x86\x92", '>', T_OP},  // →
  };
  for (size_t k = 0; k < sizeof(SYM) / sizeof(SYM[0]); k++) {
    if (starts(p, SYM[k].u)) {
      L->t = SYM[k].t;
      L->op = SYM[k].op;
      L->pos += strlen(SYM[k].u);
      return;
    }
  }
  if (strchr("+-*/^!(),[]{}", *p)) {
    L->t = T_OP;
    L->op = *p;
    L->pos++;
    return;
  }
  L->t = T_ERR;
}

/* ---------- analyse syntaxique ---------- */

typedef struct {
  lexer_t L;
  arena_t *ar;
  bool bad;
} parser_t;

static node_t *mk(parser_t *P, ntype_t t, node_t *a, node_t *b) {
  node_t *n = arena_alloc(P->ar, sizeof(node_t));
  if (!n) { P->bad = true; return NULL; }
  n->t = t;
  n->a = a;
  n->b = b;
  return n;
}

static bool is_op(parser_t *P, int c) { return P->L.t == T_OP && P->L.op == c; }

static num_t literal(const char *s, int len) {
  // Mantisse exacte si possible
  int64_t m = 0;
  int scale = 0, i = 0;
  bool dot = false, over = false;
  double dv = 0;
  for (; i < len && (isdig(s[i]) || s[i] == '.'); i++) {
    if (s[i] == '.') { dot = true; continue; }
    int dg = s[i] - '0';
    dv = dv * 10 + dg;
    if (dot) scale++;
    if (!over && (__builtin_mul_overflow(m, 10, &m) || __builtin_add_overflow(m, dg, &m))) over = true;
  }
  if (i == 0) { m = 1; dv = 1; }  // « ᴇ3 » seul = 1ᴇ3
  int ex = 0;
  if (i < len) {
    i += 3;  // ᴇ
    bool neg = false;
    if (s[i] == '-' || s[i] == '+') { neg = s[i] == '-'; i++; }
    else if (starts(s + i, "\xe2\x88\x92")) { neg = true; i += 3; }
    for (; i < len; i++) ex = ex * 10 + (s[i] - '0');
    if (neg) ex = -ex;
  }
  int p = ex - scale;
  if (!over && p > -19 && p < 19) {
    int64_t t = 1;
    for (int k = 0; k < (p < 0 ? -p : p); k++) t *= 10;
    if (p >= 0) {
      int64_t r;
      if (!__builtin_mul_overflow(m, t, &r)) return nq(r, 1);
    } else {
      return nq(m, t);
    }
  }
  return nd(dv * pow(10.0, (double)p));
}

static node_t *expr(parser_t *P);
static node_t *unary(parser_t *P);

static bool starts_primary(parser_t *P) {
  ttype_t t = P->L.t;
  return t == T_NUM || t == T_FUNC || t == T_SQRT || t == T_PI || t == T_E || t == T_X || t == T_ANS ||
         t == T_SEQ || t == T_I || t == T_VAR || t == T_UNIT || is_op(P, '(') || is_op(P, '[') || is_op(P, '{');
}

static node_t *postfix(parser_t *P);

// Entier écrit en base 2 ou 16 (« 0b101 », « 0x1F »)
static num_t based(const char *s, int len, int base) {
  int64_t v = 0;
  for (int i = 2; i < len; i++) {
    if (__builtin_mul_overflow(v, base, &v) || __builtin_add_overflow(v, hexval(s[i]), &v)) return nerr(ERR_DOMAIN);
  }
  return nq(v, 1);
}

// Éléments séparés par des virgules jusqu'à `close` (facultatif en fin de saisie)
static node_t *elements(parser_t *P, int close, int *count) {
  node_t *first = NULL, *last = NULL;
  *count = 0;
  if (is_op(P, close)) { lex(&P->L); return NULL; }
  for (;;) {
    node_t *e = expr(P);
    if (!e) { P->bad = true; return NULL; }
    if (last) last->next = e; else first = e;
    last = e;
    (*count)++;
    if (is_op(P, ',')) { lex(&P->L); continue; }
    if (is_op(P, close)) { lex(&P->L); break; }
    if (P->L.t != T_END) P->bad = true;
    break;
  }
  return first;
}

// Matrice « [[1,2][3,4]] » (ou une seule ligne « [1,2] »)
static node_t *matrix(parser_t *P) {
  node_t *m = mk(P, N_MAT, NULL, NULL);
  if (!m) return NULL;
  node_t *last = NULL;
  bool rows = is_op(P, '[');
  for (;;) {
    if (rows) {
      if (!is_op(P, '[')) break;
      lex(&P->L);
    }
    node_t *r = mk(P, N_LIST, NULL, NULL);
    if (!r) return NULL;
    r->a = elements(P, ']', &r->argc);
    if (r->argc == 0 || (m->argc > 0 && r->argc != m->idx)) { P->bad = true; return m; }
    m->idx = r->argc;
    if (last) last->next = r; else m->a = r;
    last = r;
    m->argc++;
    if (!rows) return m;
  }
  if (is_op(P, ']')) lex(&P->L);
  else if (P->L.t != T_END) P->bad = true;
  if (m->argc == 0) P->bad = true;
  return m;
}

// Nombre d'arguments acceptés par une fonction
static void arity(func_t f, int *lo, int *hi) {
  *lo = *hi = 1;
  switch (f) {
    case F_LOG: case F_ROUND: *hi = 2; break;
    case F_ROOT: case F_BINOMIAL: case F_PERMUTE: case F_GCD: case F_LCM: case F_REM: case F_QUO:
      *lo = *hi = 2; break;
    case F_DIFF: case F_SEQUENCE: *lo = *hi = 3; break;
    case F_INT: *lo = *hi = 4; break;
    case F_SUM: case F_PROD: *hi = 4; break;
    default: break;
  }
}

static node_t *primary(parser_t *P) {
  lexer_t *L = &P->L;
  node_t *n = NULL;
  switch (L->t) {
    case T_NUM:
      n = mk(P, N_NUM, NULL, NULL);
      if (n) {
        n->v = L->base == 10 ? literal(L->s + L->start, L->len) : based(L->s + L->start, L->len, L->base);
        n->idx = L->base;
        char *lit = arena_alloc(P->ar, L->len + 1);
        if (lit) {
          memcpy(lit, L->s + L->start, L->len);
          n->lit = lit;
        }
      }
      lex(L);
      return n;
    case T_PI: lex(L); return mk(P, N_PI, NULL, NULL);
    case T_E: lex(L); return mk(P, N_E, NULL, NULL);
    case T_X: lex(L); return mk(P, N_X, NULL, NULL);
    case T_ANS: lex(L); return mk(P, N_ANS, NULL, NULL);
    case T_I: lex(L); return mk(P, N_I, NULL, NULL);
    case T_VAR:
    case T_UNIT:
      n = mk(P, L->t == T_VAR ? N_VAR : N_UNIT, NULL, NULL);
      if (n) n->idx = L->op;
      lex(L);
      return n;
    case T_SEQ: {
      int which = L->op;
      lex(L);
      if (!is_op(P, '(')) { P->bad = true; return NULL; }
      lex(L);
      n = mk(P, N_SEQ, expr(P), NULL);
      if (!n) return NULL;
      n->argc = which;
      if (is_op(P, ')')) lex(L);
      else if (L->t != T_END) P->bad = true;
      return n;
    }
    case T_SQRT:
      lex(L);
      return mk(P, N_SQRT, postfix(P), NULL);
    case T_FUNC: {
      func_t f = L->f;
      lex(L);
      if (!is_op(P, '(')) { P->bad = true; return NULL; }
      lex(L);
      n = mk(P, N_FUNC, NULL, NULL);
      if (!n) return NULL;
      n->f = f;
      node_t *args = elements(P, ')', &n->argc);
      n->a = args;
      n->b = args ? args->next : NULL;
      int lo, hi;
      arity(f, &lo, &hi);
      if (n->argc < lo || n->argc > hi) P->bad = true;
      // la variable d'une somme, d'une intégrale… est une lettre
      if ((f == F_DIFF || f == F_INT || f == F_SEQUENCE || ((f == F_SUM || f == F_PROD) && n->argc == 4)) &&
          (!n->b || (n->b->t != N_VAR && n->b->t != N_X)))
        P->bad = true;
      if ((f == F_SUM || f == F_PROD) && n->argc != 1 && n->argc != 4) P->bad = true;
      return n;
    }
    case T_OP:
      if (L->op == '(') {
        lex(L);
        n = expr(P);
        if (is_op(P, ')')) lex(L);
        else if (L->t != T_END) P->bad = true;  // parenthèse fermante facultative en fin de saisie
        return n;
      }
      if (L->op == '{') {
        lex(L);
        n = mk(P, N_LIST, NULL, NULL);
        if (n) n->a = elements(P, '}', &n->argc);
        return n;
      }
      if (L->op == '[') {
        lex(L);
        return matrix(P);
      }
      /* fallthrough */
    default:
      P->bad = true;
      return NULL;
  }
}

static node_t *postfix(parser_t *P) {
  node_t *n = primary(P);
  for (;;) {
    if (is_op(P, '!')) { lex(&P->L); n = mk(P, N_FACT, n, NULL); }
    else if (is_op(P, '2')) {  // ²
      lex(&P->L);
      node_t *two = mk(P, N_NUM, NULL, NULL);
      if (two) { two->v = nq(2, 1); two->lit = "2"; two->idx = 10; }
      n = mk(P, N_POW, n, two);
    } else break;
  }
  return n;
}

static node_t *power(parser_t *P) {
  node_t *b = postfix(P);
  if (is_op(P, '^')) {
    lex(&P->L);
    return mk(P, N_POW, b, unary(P));
  }
  // nombre suivi d'unités : ils vont ensemble (10_m/2_s = 5 m/s)
  while (b && b->t != N_UNIT && P->L.t == T_UNIT) b = mk(P, N_MUL, b, power(P));
  return b;
}

static node_t *unary(parser_t *P) {
  if (is_op(P, '-')) { lex(&P->L); return mk(P, N_NEG, unary(P), NULL); }
  if (is_op(P, '+')) { lex(&P->L); return unary(P); }
  return power(P);
}

static node_t *term(parser_t *P) {
  node_t *n = unary(P);
  for (;;) {
    if (is_op(P, '*') || is_op(P, '/')) {
      int op = P->L.op;
      lex(&P->L);
      n = mk(P, op == '*' ? N_MUL : N_DIV, n, unary(P));
    } else if (starts_primary(P)) {
      n = mk(P, N_MUL, n, power(P));  // multiplication implicite (2π, 3x, 2(1+x))
    } else {
      return n;
    }
  }
}

static node_t *expr(parser_t *P) {
  node_t *n = term(P);
  while (is_op(P, '+') || is_op(P, '-')) {
    int op = P->L.op;
    lex(&P->L);
    n = mk(P, op == '+' ? N_ADD : N_SUB, n, term(P));
  }
  return n;
}

static bool complete(const node_t *n) {
  if (!n) return false;
  bool ok;
  switch (n->t) {
    case N_NEG: case N_FACT: case N_SQRT: case N_SEQ: ok = complete(n->a); break;
    case N_ADD: case N_SUB: case N_MUL: case N_DIV: case N_POW: case N_CONV:
      ok = complete(n->a) && complete(n->b); break;
    case N_FUNC: case N_LIST: case N_MAT: ok = n->argc == 0 || complete(n->a); break;
    default: ok = true;
  }
  return ok && (!n->next || complete(n->next));
}

node_t *parse(const char *src, arena_t *ar) {
  parser_t P = {{src, 0, T_END, 0, 0, 10, 0, 0}, ar, false};
  lex(&P.L);
  if (P.L.t == T_END) return NULL;
  node_t *n = expr(&P);
  if (is_op(&P, '>')) {  // conversion : « 3_km → _m »
    lex(&P.L);
    n = mk(&P, N_CONV, n, expr(&P));
  }
  if (P.bad || P.L.t != T_END || !complete(n)) return NULL;
  return n;
}

const node_t *arg3(const node_t *n) { return n->b ? n->b->next : NULL; }
const node_t *arg4(const node_t *n) { const node_t *c = arg3(n); return c ? c->next : NULL; }

/* ---------- calcul exact ---------- */

// Valeurs exactes de sin(kπ/12) quand elles s'écrivent q ou q·√r
static bool sin_table(int64_t k, num_t *out) {
  k %= 24;
  if (k < 0) k += 24;
  int sign = 1;
  if (k >= 12) { sign = -1; k -= 12; }
  if (k > 6) k = 12 - k;
  num_t v;
  switch (k) {
    case 0: v = nq(0, 1); break;
    case 2: v = nq(1, 2); break;
    case 3: v = nsurd(1, 2, 2); break;
    case 4: v = nsurd(1, 2, 3); break;
    case 6: v = nq(1, 1); break;
    default: return false;
  }
  *out = sign < 0 ? nneg(v) : v;
  return true;
}

// Angle exprimé en tours de π (t = angle/π) si c'est une fraction
static bool angle_turns(num_t a, int deg, int64_t *tn, int64_t *td) {
  if (deg) {
    if (a.k != NK_Q) return false;
    int64_t d;
    if (__builtin_mul_overflow(a.d, (int64_t)HALF(deg), &d)) return false;
    num_t t = nq(a.n, d);
    *tn = t.n;
    *td = t.d;
    return true;
  }
  if (a.k == NK_PI) { *tn = a.n; *td = a.d; return true; }
  if (a.k == NK_Q && a.n == 0) { *tn = 0; *td = 1; return true; }
  return false;
}

static num_t from_turns(int64_t n, int64_t d, int deg) {
  if (deg) return nq(n * HALF(deg), d);
  return n == 0 ? nq(0, 1) : npi(n, d);
}

static bool same(num_t a, num_t b) {
  if (a.k != b.k || a.k == NK_D || a.k == NK_ERR) return false;
  return a.n == b.n && a.d == b.d && (a.k != NK_SURD || a.r == b.r);
}

// asin exact : renvoie t (en tours de π) pour les valeurs remarquables
static bool asin_table(num_t a, int64_t *tn, int64_t *td) {
  bool neg = (a.k == NK_Q || a.k == NK_SURD) && a.n < 0;
  num_t p = neg ? nneg(a) : a;
  int64_t n, d;
  if (same(p, nq(0, 1))) { n = 0; d = 1; }
  else if (same(p, nq(1, 2))) { n = 1; d = 6; }
  else if (same(p, nsurd(1, 2, 2))) { n = 1; d = 4; }
  else if (same(p, nsurd(1, 2, 3))) { n = 1; d = 3; }
  else if (same(p, nq(1, 1))) { n = 1; d = 2; }
  else return false;
  *tn = neg ? -n : n;
  *td = d;
  return true;
}

static bool atan_table(num_t a, int64_t *tn, int64_t *td) {
  bool neg = (a.k == NK_Q || a.k == NK_SURD) && a.n < 0;
  num_t p = neg ? nneg(a) : a;
  int64_t n, d;
  if (same(p, nq(0, 1))) { n = 0; d = 1; }
  else if (same(p, nsurd(1, 3, 3))) { n = 1; d = 6; }
  else if (same(p, nq(1, 1))) { n = 1; d = 4; }
  else if (same(p, nsurd(1, 1, 3))) { n = 1; d = 3; }
  else return false;
  *tn = neg ? -n : n;
  *td = d;
  return true;
}

static num_t exact_int_or_d(double v) {
  if (fabs(v) < 9e15 && v == floor(v)) return nq((int64_t)v, 1);
  return nd(v);
}

static num_t eval_func(const node_t *n, num_t a, num_t b, int deg) {
  double x = ntod(a);
  double ang = deg ? x * M_PI / HALF(deg) : x;
  int64_t tn, td, i, j;
  switch (n->f) {
    case F_SIN: case F_COS: case F_TAN:
      if (angle_turns(a, deg, &tn, &td) && 12 % td == 0) {
        int64_t k = tn * (12 / td);
        num_t s, c;
        if (sin_table(k, &s) && sin_table(k + 6, &c)) {
          if (n->f == F_SIN) return s;
          if (n->f == F_COS) return c;
          return ndiv(s, c);
        }
      }
      if (n->f == F_SIN) return nd(sin(ang));
      if (n->f == F_COS) return nd(cos(ang));
      if (fabs(cos(ang)) < 1e-15) return nerr(ERR_UNDEF);
      return nd(tan(ang));
    case F_ASIN: case F_ACOS:
      if (fabs(x) > 1) return nerr(ERR_NONREAL);
      if (asin_table(a, &tn, &td)) {
        if (n->f == F_ACOS) {  // acos = π/2 − asin
          num_t t = nsub(nq(1, 2), nq(tn, td));
          tn = t.n;
          td = t.d;
        }
        return from_turns(tn, td, deg);
      } else {
        double r = n->f == F_ASIN ? asin(x) : acos(x);
        return nd(deg ? r * HALF(deg) / M_PI : r);
      }
    case F_ATAN:
      if (atan_table(a, &tn, &td)) return from_turns(tn, td, deg);
      return nd(deg ? atan(x) * HALF(deg) / M_PI : atan(x));
    case F_SINH: return nd(sinh(x));
    case F_COSH: return nd(cosh(x));
    case F_TANH: return nd(tanh(x));
    case F_LN:
      if (x < 0) return nerr(ERR_NONREAL);
      if (x == 0) return nerr(ERR_UNDEF);
      if (a.k == NK_Q && a.n == 1 && a.d == 1) return nq(0, 1);
      return nd(log(x));
    case F_LOG:
      if (x < 0) return nerr(ERR_NONREAL);
      if (x == 0) return nerr(ERR_UNDEF);
      if (n->argc == 2) {
        double bb = ntod(b);
        if (bb <= 0 || bb == 1) return nerr(ERR_UNDEF);
        return nd(log(x) / log(bb));
      }
      if (a.k == NK_Q && (a.n == 1 || a.d == 1)) {  // puissances de 10 exactes
        int64_t v = a.n == 1 ? a.d : a.n, k = 0;
        while (v % 10 == 0) { v /= 10; k++; }
        if (v == 1) return nq(a.n == 1 ? -k : k, 1);
      }
      return nd(log10(x));
    case F_EXP:
      if (nzero(a)) return nq(1, 1);
      return nd(exp(x));
    case F_ABS:
      if (a.k == NK_D) return nd(fabs(a.v));
      if (a.n < 0) return nneg(a);
      return a;
    case F_ROOT:
      if (!nint(b, &j) || j == 0) return nd(pow(x, 1.0 / ntod(b)));
      return npow(a, nq(1, j));
    case F_FLOOR:
      if (a.k == NK_Q) return nq((a.n >= 0 ? a.n / a.d : -((-a.n + a.d - 1) / a.d)), 1);
      return exact_int_or_d(floor(x));
    case F_CEIL:
      if (a.k == NK_Q) return nq((a.n >= 0 ? (a.n + a.d - 1) / a.d : -((-a.n) / a.d)), 1);
      return exact_int_or_d(ceil(x));
    case F_ROUND: {
      int64_t dg = 0;
      if (n->argc == 2 && !nint(b, &dg)) return nerr(ERR_DOMAIN);
      double f = pow(10.0, (double)dg), r = round(x * f) / f;
      if (dg <= 0) return exact_int_or_d(r);
      return nd(r);
    }
    case F_BINOMIAL: case F_PERMUTE:
      if (!nint(a, &i) || !nint(b, &j) || i < 0 || j < 0) return nerr(ERR_DOMAIN);
      if (j > i) return nq(0, 1);
      {
        num_t r = nq(1, 1);
        int64_t kk = n->f == F_BINOMIAL && j > i - j ? i - j : j;
        for (int64_t t = 1; t <= kk; t++) {
          r = nmul(r, nq(i - kk + t, n->f == F_BINOMIAL ? t : 1));
          if (r.k == NK_D && isinf(r.v)) break;
        }
        return r;
      }
    case F_GCD: case F_LCM:
      if (!nint(a, &i) || !nint(b, &j)) return nerr(ERR_DOMAIN);
      {
        int64_t p = i < 0 ? -i : i, q = j < 0 ? -j : j, g0 = p, g1 = q;
        while (g1) { int64_t t = g0 % g1; g0 = g1; g1 = t; }
        if (n->f == F_GCD) return nq(g0, 1);
        if (g0 == 0) return nq(0, 1);
        return nmul(nq(p / g0, 1), nq(q, 1));
      }
    case F_REM: case F_QUO:
      if (!nint(a, &i) || !nint(b, &j)) return nerr(ERR_DOMAIN);
      if (j == 0) return nerr(ERR_UNDEF);
      {
        int64_t q = i / j, r = i % j;
        if (r < 0) { r += j < 0 ? -j : j; q += j < 0 ? 1 : -1; }  // reste positif
        return nq(n->f == F_REM ? r : q, 1);
      }
    case F_RE: case F_CONJ: return a;
    case F_IM: return nq(0, 1);
    case F_ARG:
      if (nzero(a)) return nerr(ERR_UNDEF);
      return x > 0 ? nq(0, 1) : from_turns(1, 1, deg);
    default:
      return nerr(ERR_SYNTAX);
  }
}

num_t eval_fn(const node_t *n, num_t a, num_t b, int deg) { return nfinish(eval_func(n, a, b, deg)); }

num_t eval_exact(const node_t *n, num_t ans, int deg) {
  if (!n) return nerr(ERR_SYNTAX);
  num_t a, b;
  switch (n->t) {
    case N_NUM: return n->v;
    case N_PI: return npi(1, 1);
    case N_E: return nd(M_E);
    case N_X: return nerr(ERR_X);
    case N_ANS: return ans;
    case N_I: return nerr(ERR_NONREAL);
    case N_SEQ:
      if (!g_seq_eval) return nerr(ERR_SYNTAX);
      a = eval_exact(n->a, ans, deg);
      if (a.k == NK_ERR) return a;
      return nd(g_seq_eval(n->argc, ntod(a)));
    case N_NEG: return nneg(eval_exact(n->a, ans, deg));
    case N_SQRT: return nsqrt(eval_exact(n->a, ans, deg));
    case N_FACT: return nfact(eval_exact(n->a, ans, deg));
    case N_FUNC:
      a = eval_exact(n->a, ans, deg);
      if (a.k == NK_ERR) return a;
      b = n->argc == 2 ? eval_exact(n->b, ans, deg) : nq(0, 1);
      if (b.k == NK_ERR) return b;
      return nfinish(eval_func(n, a, b, deg));
    default: break;
  }
  a = eval_exact(n->a, ans, deg);
  if (a.k == NK_ERR) return a;
  b = eval_exact(n->b, ans, deg);
  if (b.k == NK_ERR) return b;
  switch (n->t) {
    case N_ADD: return nadd(a, b);
    case N_SUB: return nsub(a, b);
    case N_MUL: return nmul(a, b);
    case N_DIV: return ndiv(a, b);
    case N_POW:
      if (n->a->t == N_E) {  // e^x
        if (nzero(b)) return nq(1, 1);
        return nd(exp(ntod(b)));
      }
      return npow(a, b);
    default: return nerr(ERR_SYNTAX);
  }
}

/* ---------- calcul décimal rapide ---------- */

uint32_t g_var_set = 0;
double g_var_d[26];
double g_ans_d = 0;
#define VX ('x' - 'a')
static double dmax(double a, double b) { return a > b ? a : b; }

// Lie la variable v à une valeur décimale ; renvoie l'état précédent
typedef struct { bool set; double val; } saved_var_t;
static saved_var_t bind(int v, double val) {
  saved_var_t s = {(g_var_set >> v) & 1, g_var_d[v]};
  g_var_set |= 1u << v;
  g_var_d[v] = val;
  return s;
}
static void unbind(int v, saved_var_t s) {
  if (s.set) g_var_set |= 1u << v; else g_var_set &= ~(1u << v);
  g_var_d[v] = s.val;
}
static int var_of(const node_t *n) { return n->t == N_X ? VX : n->idx; }

static double at(const node_t *f, int v, double t, int deg) {
  saved_var_t s = bind(v, t);
  double r = eval_d(f, t, g_ans_d, deg);
  unbind(v, s);
  return r;
}

// Gauss-Kronrod 7-15 sur [a, b]
static double gk15(const node_t *f, int v, double a, double b, int deg, double *err) {
  static const double xk[8] = {0.991455371120812639, 0.949107912342758525, 0.864864423359769073,
                               0.741531185599394440, 0.586087235467691130, 0.405845151377397167,
                               0.207784955007898468, 0.0};
  static const double wk[8] = {0.022935322010529225, 0.063092092629978553, 0.104790010322250184,
                               0.140653259715525919, 0.169004726639267903, 0.190350578064785410,
                               0.204432940075298892, 0.209482141084727828};
  static const double wg[4] = {0.129484966168869693, 0.279705391489276668, 0.381830050505118945,
                               0.417959183673469388};
  double c = (a + b) / 2, h = (b - a) / 2;
  double fc = at(f, v, c, deg), rk = fc * wk[7], rg = fc * wg[3];
  for (int j = 0; j < 7; j++) {
    double x = h * xk[j], f1 = at(f, v, c - x, deg), f2 = at(f, v, c + x, deg);
    rk += wk[j] * (f1 + f2);
    if (j % 2 == 1) rg += wg[j / 2] * (f1 + f2);
  }
  *err = fabs((rk - rg) * h);
  return rk * h;
}

static double adapt(const node_t *f, int v, double a, double b, int deg, double tol, int depth) {
  double err, r = gk15(f, v, a, b, deg, &err);
  if (!isfinite(r)) return NAN;
  if (err <= tol || depth >= 12) return r;
  double m = (a + b) / 2;
  return adapt(f, v, a, m, deg, tol / 2, depth + 1) + adapt(f, v, m, b, deg, tol / 2, depth + 1);
}

double num_integrate(const node_t *f, int v, double a, double b, int deg) {
  if (!isfinite(a) || !isfinite(b)) return NAN;
  if (a == b) return 0;
  double err, r0 = gk15(f, v, a, b, deg, &err);
  return adapt(f, v, a, b, deg, dmax(1e-12, fabs(r0) * 1e-12), 0);
}

// Dérivée par la méthode de Ridders (extrapolation de Richardson)
double num_diff(const node_t *f, int v, double a, int deg) {
  const int N = 8;
  double t[8][8], h = 0.1 * dmax(1.0, fabs(a)), best = NAN, errbest = INFINITY;
  t[0][0] = (at(f, v, a + h, deg) - at(f, v, a - h, deg)) / (2 * h);
  for (int i = 1; i < N; i++) {
    h /= 1.4;
    t[0][i] = (at(f, v, a + h, deg) - at(f, v, a - h, deg)) / (2 * h);
    double fac = 1.96;
    for (int j = 1; j <= i; j++) {
      t[j][i] = (t[j - 1][i] * fac - t[j - 1][i - 1]) / (fac - 1);
      fac *= 1.96;
      double e = dmax(fabs(t[j][i] - t[j - 1][i]), fabs(t[j][i] - t[j - 1][i - 1]));
      if (e <= errbest) { errbest = e; best = t[j][i]; }
    }
    if (fabs(t[i][i] - t[i - 1][i - 1]) >= 2 * errbest) break;
  }
  return best;
}

static double sum_d(const node_t *n, int deg, bool prod) {
  const node_t *lo = arg3(n), *hi = arg4(n);
  double a = eval_d(lo, 0, g_ans_d, deg), b = eval_d(hi, 0, g_ans_d, deg);
  if (!isfinite(a) || !isfinite(b) || a != floor(a) || b != floor(b) || b - a > 1e6) return NAN;
  int v = var_of(n->b);
  double r = prod ? 1 : 0;
  for (double k = a; k <= b; k++) {
    double t = at(n->a, v, k, deg);
    r = prod ? r * t : r + t;
  }
  return r;
}

double eval_d(const node_t *n, double x, double ans, int deg) {
  if (!n) return NAN;
  if (n->t == N_FUNC) {  // fonctions avec une variable liée : arguments évalués à part
    switch (n->f) {
      case F_INT:
        return num_integrate(n->a, var_of(n->b), eval_d(arg3(n), x, ans, deg), eval_d(arg4(n), x, ans, deg), deg);
      case F_DIFF:
        return num_diff(n->a, var_of(n->b), eval_d(arg3(n), x, ans, deg), deg);
      case F_SUM: case F_PROD:
        return n->argc == 4 ? sum_d(n, deg, n->f == F_PROD) : NAN;
      default: break;
    }
  }
  double a = 0, b = 0;
  if (n->a) a = eval_d(n->a, x, ans, deg);
  if (n->b) b = eval_d(n->b, x, ans, deg);
  double ang = deg ? a * M_PI / HALF(deg) : a;
  switch (n->t) {
    case N_NUM: return ntod(n->v);
    case N_PI: return M_PI;
    case N_E: return M_E;
    case N_X: return (g_var_set >> VX) & 1 ? g_var_d[VX] : x;
    case N_VAR: return (g_var_set >> n->idx) & 1 ? g_var_d[n->idx] : NAN;
    case N_ANS: return ans;
    case N_SEQ: return g_seq_eval ? g_seq_eval(n->argc, a) : NAN;
    case N_I: return NAN;  // non réel
    case N_NEG: return -a;
    case N_ADD: return a + b;
    case N_SUB: return a - b;
    case N_MUL: return a * b;
    case N_DIV: return b == 0 ? NAN : a / b;
    case N_POW:
      if (n->a->t == N_E) return exp(b);
      if (a < 0 && b != floor(b)) {
        double inv = 1 / b, r = round(inv);
        if (fabs(inv - r) < 1e-9 && ((long long)r & 1)) return -pow(-a, b);
        return NAN;
      }
      return pow(a, b);
    case N_FACT: return (a < 0 || a != floor(a)) ? NAN : tgamma(a + 1);
    case N_SQRT: return a < 0 ? NAN : sqrt(a);
    case N_FUNC:
      switch (n->f) {
        case F_SIN: return sin(ang);
        case F_COS: return cos(ang);
        case F_TAN: return tan(ang);
        case F_ASIN: { double r = asin(a); return deg ? r * HALF(deg) / M_PI : r; }
        case F_ACOS: { double r = acos(a); return deg ? r * HALF(deg) / M_PI : r; }
        case F_ATAN: { double r = atan(a); return deg ? r * HALF(deg) / M_PI : r; }
        case F_SINH: return sinh(a);
        case F_COSH: return cosh(a);
        case F_TANH: return tanh(a);
        case F_LN: return a <= 0 ? NAN : log(a);
        case F_LOG: return a <= 0 ? NAN : (n->argc == 2 ? log(a) / log(b) : log10(a));
        case F_EXP: return exp(a);
        case F_ABS: return fabs(a);
        case F_ROOT: return (a < 0 && fmod(b, 2) == 1) ? -pow(-a, 1 / b) : pow(a, 1 / b);
        case F_FLOOR: return floor(a);
        case F_CEIL: return ceil(a);
        case F_ROUND: { double f = pow(10.0, n->argc == 2 ? b : 0); return round(a * f) / f; }
        case F_RE: case F_CONJ: return a;
        case F_IM: return 0;
        default:
          if (n->f >= F_DET && n->f <= F_SEQUENCE) return NAN;  // matrices et listes
          return ntod(eval_func(n, nd(a), nd(b), deg));
      }
    default: return NAN;
  }
}

bool uses_x(const node_t *n) {
  if (!n) return false;
  if (n->t == N_X) return true;
  return uses_x(n->a) || uses_x(n->b) || uses_x(n->next);
}

bool uses_i(const node_t *n) {
  if (!n) return false;
  if (n->t == N_I) return true;
  return uses_i(n->a) || uses_i(n->b) || uses_i(n->next);
}
