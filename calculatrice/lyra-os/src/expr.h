// Lyra pour NumWorks : analyse des expressions et calcul (exact ou décimal).
#ifndef LYRA_EXPR_H
#define LYRA_EXPR_H

#include <stddef.h>

#include "num.h"

typedef enum {
  N_NUM, N_PI, N_E, N_X, N_ANS,
  N_NEG, N_ADD, N_SUB, N_MUL, N_DIV, N_POW, N_FACT,
  N_FUNC, N_SQRT,
  N_SEQ,  // terme d'une suite : argc = 0, 1, 2 pour u, v, w ; a = rang
  N_I,    // nombre imaginaire i
} ntype_t;

typedef enum {
  F_SIN, F_COS, F_TAN, F_ASIN, F_ACOS, F_ATAN, F_SINH, F_COSH, F_TANH,
  F_LN, F_LOG, F_EXP, F_ABS, F_ROOT, F_FLOOR, F_CEIL, F_ROUND,
  F_BINOMIAL, F_PERMUTE, F_GCD, F_LCM, F_ARG, F_RE, F_IM, F_CONJ, F_COUNT
} func_t;

typedef struct node {
  ntype_t t;
  func_t f;
  num_t v;                 // N_NUM
  const char *lit;         // texte du nombre tel que saisi (N_NUM)
  struct node *a, *b;      // opérandes / arguments
  int argc;
} node_t;

// Zone mémoire pour les nœuds d'une analyse
typedef struct {
  char *buf;
  size_t size, used;
} arena_t;

void *arena_alloc(arena_t *ar, size_t n);

extern const char *const FUNC_NAMES[F_COUNT];

// Analyse `src` ; renvoie NULL en cas d'erreur de syntaxe
node_t *parse(const char *src, arena_t *ar);
// Calcul exact (repli en décimal) ; ans = dernier résultat
num_t eval_exact(const node_t *n, num_t ans, int deg);
// Calcul décimal rapide (pour les courbes), x = valeur de la variable
double eval_d(const node_t *n, double x, double ans, int deg);
bool uses_x(const node_t *n);
bool uses_i(const node_t *n);

// Angle : `deg` vaut 0 (radians), 1 (degrés) ou 2 (grades)
// Calcul avec les nombres complexes (en décimal) ; false si non défini
typedef struct { double re, im; } cx_t;
bool eval_cx(const node_t *n, cx_t ans, int deg, cx_t *out);

// Mode « suites » : la variable s'écrit n et u(…), v(…), w(…) désignent des termes.
extern bool g_expr_seq;
extern double (*g_seq_eval)(int which, double index);

#endif
