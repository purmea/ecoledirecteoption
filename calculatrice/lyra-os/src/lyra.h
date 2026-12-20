// Lyra : réglages partagés et points d'entrée des applications.
#ifndef LYRA_H
#define LYRA_H

#include <stdbool.h>

typedef struct {
  bool deg;      // unité d'angle : degrés (sinon radians)
  bool decimal;  // résultats seulement en décimal (sinon exact + décimal)
  int brightness;  // luminosité de 1 à 5
} settings_t;

extern settings_t g_settings;

// Chaque application rend la main quand l'utilisateur revient à l'accueil Lyra
void app_calculs(void);
void app_grapheur(void);
void app_parametres(void);
void app_python(void);
void app_stats(void);
void app_probas(void);
void app_inference(void);
void app_equations(void);
void app_suites(void);
void app_regressions(void);
void app_elements(void);
void app_finance(void);
void app_bientot(const char *name);  // application pas encore disponible

#endif
