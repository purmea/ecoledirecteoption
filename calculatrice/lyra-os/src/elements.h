// Lyra : données des éléments chimiques.
#ifndef LYRA_ELEMENTS_H
#define LYRA_ELEMENTS_H

#include <stdint.h>

#define NELEM 118

typedef struct {
  const char *sym, *name, *conf;  // symbole, nom, configuration électronique
  float mass;                     // masse molaire (g/mol)
  float en;                       // électronégativité de Pauling
  float melt, boil;               // fusion, ébullition (°C)
  float dens;                     // masse volumique (g/cm³)
  float radius;                   // rayon atomique (pm)
  float ion, aff;                 // 1re énergie d'ionisation, affinité électronique (eV)
  uint8_t group, period;          // groupe 0 : aucun (bloc f)
  char block;
  uint8_t family;                 // voir FAMILIES dans app_elements.c
  uint8_t col, row;               // place dans le tableau (lignes 8 et 9 : bloc f)
} element_t;

extern const element_t ELEMENTS[NELEM];

#endif
