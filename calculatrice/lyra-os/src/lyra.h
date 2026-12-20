// Lyra : réglages partagés et points d'entrée des applications.
#ifndef LYRA_H
#define LYRA_H

#include <stdbool.h>

// Réglages (fichier « reglages.lyr ») ; LYRA_SETTINGS_V change quand la forme change
#define LYRA_SETTINGS_V 4
enum { ANG_RAD, ANG_DEG, ANG_GRAD };
enum { DISP_DEC, DISP_SCI, DISP_ENG };
enum { CPLX_REAL, CPLX_ALG, CPLX_EXP };
typedef struct {
  int version;     // LYRA_SETTINGS_V
  int angle;       // ANG_RAD, ANG_DEG ou ANG_GRAD
  int display;     // format des résultats : DISP_DEC, DISP_SCI, DISP_ENG
  int digits;      // chiffres significatifs (1 à 14)
  bool linear;     // écriture en ligne (sinon naturelle, en 2D)
  int complex;     // forme complexe : CPLX_REAL, CPLX_ALG, CPLX_EXP
  int brightness;  // luminosité de 1 à 10
  int sleep;       // mise en veille : 0 à 3 (30 s, 1 min, 2 min, 5 min)
  bool dark;       // accessibilité : mode sombre
  bool py_small;   // police Python petite (sinon grande)
  int country;     // pays (indice dans la liste des Paramètres)
  int led;         // LED : 0 éteinte, sinon couleur (voir plat_led)
} settings_t;
#define SETTINGS_DEFAULT {LYRA_SETTINGS_V, ANG_RAD, DISP_DEC, 10, false, CPLX_REAL, 10, 2, false, true, 0, 0}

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
