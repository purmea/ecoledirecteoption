// Lyra pour NumWorks : analyse des expressions et calcul (exact ou décimal).
#ifndef LYRA_EXPR_H
#define LYRA_EXPR_H

#include <stddef.h>
#include <stdint.h>

#include "num.h"

typedef enum {
  N_NUM, N_PI, N_E, N_X, N_ANS,
  N_NEG, N_ADD, N_SUB, N_MUL, N_DIV, N_POW, N_FACT,
  N_FUNC, N_SQRT,
  N_SEQ,  // terme d'une suite : argc = 0, 1, 2 pour u, v, w ; a = rang
  N_I,    // nombre imaginaire i
  N_VAR,   // variable d'une lettre (idx : 0 pour a … 25 pour z)
  N_UNIT,  // unité (idx dans la table des unités, voir unites.h)
  N_LIST,  // liste {a, b, …} : a = premier élément, les suivants chaînés par next ; argc = nombre
  N_MAT,   // matrice [[…][…]] : a = première ligne (N_LIST), chaînées par next ; argc lignes, idx colonnes
  N_CONV,  // a → b : conversion dans l'unité b
} ntype_t;

typedef enum {
  F_SIN, F_COS, F_TAN, F_ASIN, F_ACOS, F_ATAN, F_SINH, F_COSH, F_TANH,
  F_LN, F_LOG, F_EXP, F_ABS, F_ROOT, F_FLOOR, F_CEIL, F_ROUND,
  F_BINOMIAL, F_PERMUTE, F_GCD, F_LCM, F_ARG, F_RE, F_IM, F_CONJ,
  F_DIFF, F_INT, F_SUM, F_PROD,                       // analyse (variable en 2e argument)
  F_DET, F_INV, F_TRANS, F_TRACE, F_DIM, F_IDENT, F_REF, F_RREF,  // matrices
  F_MEAN, F_MED, F_MIN, F_MAX, F_SORT, F_STDDEV, F_VARIANCE, F_SEQUENCE,  // listes
  F_REM, F_QUO,
  F_COUNT
} func_t;

typedef struct node {
  ntype_t t;
  func_t f;
  num_t v;                 // N_NUM
  const char *lit;         // texte du nombre tel que saisi (N_NUM)
  struct node *a, *b;      // opérandes / arguments
  struct node *next;       // argument suivant (3e, 4e…) ou élément suivant d'une liste
  int argc;
  int idx;                 // N_VAR, N_UNIT, N_MAT (colonnes) ; base d'un nombre (2, 16)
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
// Fonction d'un argument réel, en exact quand c'est possible (sin, ln, abs, floor…)
num_t eval_fn(const node_t *n, num_t a, num_t b, int deg);
// 3e et 4e arguments d'une fonction (NULL s'il n'y en a pas)
const node_t *arg3(const node_t *n);
const node_t *arg4(const node_t *n);

/* Variables liées par une somme, un produit, une intégrale ou une dérivée
 * (lettres a à z) : valeur décimale utilisée par eval_d. */
extern uint32_t g_var_set;
extern double g_var_d[26];
// Valeur de ans pour ces calculs décimaux
extern double g_ans_d;
// Calcul décimal : intégrale, dérivée en un point (variable v), somme, produit
double num_integrate(const node_t *f, int v, double a, double b, int deg);
double num_diff(const node_t *f, int v, double a, int deg);

// Angle : `deg` vaut 0 (radians), 1 (degrés) ou 2 (grades)
// Calcul avec les nombres complexes (en décimal) ; false si non défini
typedef struct { double re, im; } cx_t;
bool eval_cx(const node_t *n, cx_t ans, int deg, cx_t *out);
// Fonction, puissance et racine carrée de nombres complexes (en décimal)
bool cx_call(const node_t *n, cx_t a, cx_t b, int deg, cx_t *r);
bool cx_power(cx_t a, cx_t b, cx_t *r);
cx_t cx_sqrt(cx_t a);

// Mode « suites » : la variable s'écrit n et u(…), v(…), w(…) désignent des termes.
extern bool g_expr_seq;
extern double (*g_seq_eval)(int which, double index);

#endif
