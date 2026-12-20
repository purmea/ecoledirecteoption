// Lyra : interface entre l'application Python et MicroPython.
#ifndef LYRA_PY_H
#define LYRA_PY_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Fournies par lyra_port.c */
void lyra_py_start(void *heap, size_t heap_size, void *stack_top, size_t stack_limit);
void lyra_py_stop(void);
bool lyra_py_running(void);
void lyra_py_forget(void);  // l'état précédent est perdu (retour à l'accueil)
// Exécute du code ; single : ligne de console (la valeur d'une expression est affichée)
void lyra_py_exec(const char *src, bool single);
// La saisie de console attend une suite (bloc ouvert, parenthèse non fermée…)
bool lyra_py_incomplete(const char *src);

/* Fournies par l'application (app_python.c) */
void py_app_out(const char *s, size_t n);           // texte écrit par le programme
int py_app_input(char *buf, int max);               // ligne tapée ; -1 si interrompu
const char *py_app_script(const char *name, size_t *len);  // script « name.py » (NULL si absent)
void py_app_canvas(void);                            // premier dessin : l'écran devient une toile
bool py_app_canvas_on(void);

#ifdef __cplusplus
}
#endif

#endif
