// Lyra : mémoire partagée par les applications (une seule tourne à la fois).
#ifndef LYRA_WORK_H
#define LYRA_WORK_H

#include <stdbool.h>

// Mémoire de travail : calculs intermédiaires, jamais gardée
#define WORK_SIZE 12000
extern union work_u {
  char c[WORK_SIZE];
  double d[WORK_SIZE / sizeof(double)];
} g_work;

/* Mémoire de l'application en cours : ses données (gardées dans le stockage
 * quand on la quitte) suivies d'une zone libre. */
#define APP_SIZE 9216
extern union app_u {
  char c[APP_SIZE];
  double d[APP_SIZE / sizeof(double)];
} g_app;

// Charge l'état « name » (taille size) au début de g_app ; false si l'état est
// neuf (mis à zéro). L'état sera enregistré quand on quittera l'application.
bool app_load(const char *name, int size);
void app_leave(void);
// Appelée par app_leave (par exemple pour enregistrer un script ouvert)
extern void (*g_leave_hook)(void);
// Début de la zone libre après l'état (aligné sur 8 octets)
#define APP_FREE(state_size) (g_app.c + (((state_size) + 7) & ~7))

#endif
