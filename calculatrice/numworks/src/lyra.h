// Lyra pour NumWorks : réglages partagés et points d'entrée des applications.
#ifndef LYRA_H
#define LYRA_H

#include <stdbool.h>

typedef struct {
  bool deg;      // unité d'angle : degrés (sinon radians)
  bool decimal;  // résultats seulement en décimal (sinon exact + décimal)
} settings_t;

extern settings_t g_settings;

// Chaque application rend la main quand l'utilisateur revient à l'accueil Lyra
void app_calculs(void);
void app_grapheur(void);
void app_parametres(void);

#endif
