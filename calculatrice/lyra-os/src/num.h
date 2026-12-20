// Lyra pour NumWorks : nombres exacts (fractions, q·√r, q·π) avec repli en décimal.
#ifndef LYRA_NUM_H
#define LYRA_NUM_H

#include <math.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.7182818284590452354
#endif
#include <stdbool.h>
#include <stdint.h>

typedef enum { NK_Q, NK_SURD, NK_PI, NK_D, NK_ERR } nkind_t;

typedef enum {
  ERR_NONE = 0,
  ERR_SYNTAX,
  ERR_UNDEF,     // résultat non défini (division par 0, ...)
  ERR_NONREAL,   // résultat non réel
  ERR_DOMAIN,    // argument hors du domaine de la fonction
  ERR_X,         // la variable x n'a pas de valeur ici
  ERR_VAR,       // variable sans valeur
  ERR_DIM,       // dimensions incompatibles (matrices, listes)
  ERR_UNIT,      // unités incompatibles
  ERR_MEM,       // mémoire insuffisante
  ERR_BIG,       // résultat trop grand pour être affiché
} err_t;

typedef struct {
  nkind_t k;
  int64_t n, d;  // fraction n/d (d > 0, irréductible)
  int64_t r;     // radicande sans facteur carré (NK_SURD)
  double v;      // valeur décimale (NK_D)
  err_t err;
} num_t;

num_t nq(int64_t n, int64_t d);
num_t nd(double v);
num_t nerr(err_t e);
num_t npi(int64_t n, int64_t d);
num_t nsurd(int64_t n, int64_t d, int64_t r);  // simplifie √r

double ntod(num_t a);
bool nzero(num_t a);
bool nint(num_t a, int64_t *out);  // entier exact ?
num_t nneg(num_t a);
num_t nadd(num_t a, num_t b);
num_t nsub(num_t a, num_t b);
num_t nmul(num_t a, num_t b);
num_t ndiv(num_t a, num_t b);
num_t npow(num_t a, num_t b);
num_t nsqrt(num_t a);
num_t nfact(num_t a);
num_t nfinish(num_t a);  // vérifie NaN / infini

// Décimal avec `sig` chiffres significatifs ; renvoie true si l'écriture est exacte
bool fmt_double(double v, char *out, int sig);
// Décimal selon les Paramètres (format et chiffres significatifs)
void fmt_result(double v, char *out);
// Écriture linéaire réutilisable dans une saisie (ex. « 3√(2)/4 », « 2π/3 »)
void num_linear(num_t a, char *out, int max);
const char *err_text(err_t e);

#endif
