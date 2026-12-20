/* Lyra : calcul complet de l'application Calculs (nombres complexes exacts,
 * matrices, listes, unités, variables, sommes, intégrales et dérivées). */
#ifndef LYRA_VALEUR_H
#define LYRA_VALEUR_H

#include "expr.h"
#include "unites.h"

#define OUT_MAX 160   // résultat exact, écrit en ligne
#define ALT_MAX 64    // valeur décimale
#define VAR_SLOTS 8   // variables mémorisées (« 3→a »)
#define VAR_LEN 96

typedef struct {
  char name[VAR_SLOTS];  // lettre de la variable, 0 si la case est libre
  char txt[VAR_SLOTS][VAR_LEN];
} vars_t;

typedef struct {
  err_t err;
  bool approx;          // la valeur décimale est approchée (≈ plutôt que =)
  bool stored;          // affectation « … → a »
  bool cplx;            // résultat non réel
  char out[OUT_MAX];    // résultat exact (réutilisable dans une saisie)
  char alt[ALT_MAX];    // valeur décimale (vide si elle n'apporte rien)
  char ans[OUT_MAX];    // résultat en pleine précision (pour ans et les variables)
} vres_t;

// Variables de l'application Calculs (NULL : aucune)
extern vars_t *g_vars;
// Calcule `src` ; `ans` est le texte du dernier résultat (ou NULL)
void val_compute(const char *src, const char *ans, vres_t *r);

#endif
