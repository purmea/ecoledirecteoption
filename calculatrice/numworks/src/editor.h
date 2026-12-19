// Lyra pour NumWorks : ligne de saisie (curseur, insertion, effacement).
#ifndef LYRA_EDITOR_H
#define LYRA_EDITOR_H

#include <stdbool.h>

#include "ui.h"

#define ED_MAX 200

typedef struct {
  char buf[ED_MAX + 1];
  int len, cur;   // en octets
  int first;      // premier caractère affiché
} editor_t;

void ed_clear(editor_t *e);
void ed_set(editor_t *e, const char *s);
void ed_insert(editor_t *e, const char *s);
// Traite une touche de saisie ; renvoie false si elle ne concerne pas la ligne
bool ed_key(editor_t *e, eadk_event_t ev);
void ed_draw(editor_t *e, int x, int y, int w, const char *prefix, bool caret, color_t bg);
// Fenêtre de saisie modale : renvoie false si annulée
bool prompt(const char *title, const char *label, char *out, int max);

#endif
