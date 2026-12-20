// Lyra pour NumWorks : affichage des expressions en 2D (fractions, racines, puissances).
#ifndef LYRA_LAYOUT_H
#define LYRA_LAYOUT_H

#include "expr.h"
#include "ui.h"

typedef enum {
  D_TEXT, D_ROW, D_FRAC, D_POW, D_SQRT, D_PAREN,
  D_MAT,  // matrice : cellules chaînées par `next` à partir de a (rows × cols)
  D_BIG,  // grand symbole (Σ, Π, ∫) avec ses bornes : a en bas, b en haut
  D_SUB,  // a suivi de b en indice (« |x=2 » d'une dérivée)
} dtype_t;

typedef struct dnode {
  dtype_t t;
  const char *s;             // D_TEXT
  struct dnode *a, *b;       // enfants (D_ROW : liste chaînée par `next`)
  struct dnode *next;
  int w, h, mid;             // mesures (mid = axe horizontal depuis le haut)
  int rows, cols;            // D_MAT
} dnode_t;

dnode_t *lay_expr(const node_t *n, arena_t *ar);
dnode_t *lay_num(num_t v, arena_t *ar);
dnode_t *lay_text(const char *s, arena_t *ar);
dnode_t *lay_row2(dnode_t *a, dnode_t *b, arena_t *ar);
void lay_measure(dnode_t *d, bool small);
void lay_draw(const dnode_t *d, int x, int y, bool small, color_t fg, color_t bg);

#endif
