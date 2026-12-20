// Lyra : unités de mesure de l'application Calculs (« 3_km », « 2_h→_min »).
#ifndef LYRA_UNITES_H
#define LYRA_UNITES_H

#include <stdint.h>

#define NDIM 7  // exposants : m, kg, s, A, K, mol, cd

typedef struct {
  const char *name;    // nom sans « _ »
  int8_t cat;          // catégorie (UNIT_CATS)
  int8_t dim[NDIM];
  int64_t n, d;        // facteur exact n/d vers le Système international (d = 0 : facteur f)
  double f;
  const char *label;   // nom en clair
} unit_t;

extern const unit_t UNITS[];
extern const int UNIT_COUNT;
extern const char *const UNIT_CATS[];
extern const int UNIT_NCATS;

// Indice de l'unité nommée (len octets), -1 si inconnue
int unit_find(const char *name, int len);
// Unité dont les dimensions sont exactement dim et le facteur 1 (N, J, W…), -1 sinon
int unit_best(const int8_t *dim, double v);
int unit_named_si(const int8_t *dim);

#endif
