// Lyra : éléments d'interface partagés (saisie de nombres, listes, tableaux, repères).
#ifndef LYRA_WIDGETS_H
#define LYRA_WIDGETS_H

#include <stdbool.h>

#include "ui.h"

#define TAB_H 20
#define CY (SB_H + TAB_H)  // haut du contenu sous les onglets

/* ---------- nombres ---------- */

// Écriture décimale avec `sig` chiffres (« non défini » pour NaN, -0 → 0)
void fmt_num(double v, char *out, int sig);
// Même chose en réduisant les chiffres pour tenir dans `width` pixels (petite police)
void fmt_fit(double v, char *out, int width);
// Fenêtre de saisie d'une expression évaluée ; false si annulée ou invalide
bool input_number(const char *title, const char *label, double *v);
bool input_int(const char *title, const char *label, int *v, int lo, int hi);
// Évalue une expression sans variable ; NAN si invalide
double eval_text(const char *s);

// Ligne de saisie en bas de l'écran ; false si annulée (redraw : redessine le fond)
bool edit_bottom(const char *prefix, char *buf, int max, void (*redraw)(void));
// Même chose avec une boîte à outils choisie (libellés et textes insérés)
bool edit_bottom_ex(const char *prefix, char *buf, int max, void (*redraw)(void),
                    const char *const *items, const char *const *ins, int nitems);

/* ---------- écrans ---------- */

void content_clear(int y0);              // fond gris clair de y0 au bas de l'écran
void hint(const char *s, color_t bg);    // aide d'une ligne tout en bas
void message(const char *s);             // message bref puis attente
// Fenêtre d'information (lignes séparées par '\n') ; attend une touche
void info_box(const char *title, const char *body);

/* ---------- liste « libellé … valeur » ---------- */

typedef void (*row_fn)(int i, char *label, char *value, void *ctx);
// Dessine les lignes entre y0 et y1 ; *top suit la ligne choisie (sel < 0 : aucune)
void list_draw(int y0, int y1, int n, int sel, int *top, row_fn get, void *ctx, bool big);
// Haut / bas dans une liste ; renvoie false si l'événement ne la concerne pas.
// En haut de la liste, « haut » renvoie false (pour remonter aux onglets).
bool list_nav(ev_t e, int n, int *sel);

/* ---------- tableau de résultats : libellés puis une colonne par série ---------- */

typedef void (*cell_fn)(int row, int col, char *label, char *value, void *ctx);  // col -1 : libellé
void vtable_draw(int y0, int y1, int nrows, int ncols, int sel, int *top, const char *const *heads,
                 const color_t *colors, cell_fn get, void *ctx);

/* ---------- tableau de données (séries de deux colonnes) ---------- */

#define DT_MAX 100
typedef struct {
  double v[2][DT_MAX];
  int n;
} series_t;

typedef struct {
  series_t *ser;
  int nser;
  const char *const *names;  // 2 × nser en-têtes
  const color_t *colors;     // nser couleurs
  double def2;               // valeur de la 2e colonne pour une nouvelle ligne (NAN : vide)
  int *c, *r, *first, *top;  // curseur et défilement (gardés par l'application)
} dtable_t;

enum { DT_DONE, DT_UP, DT_IGNORED };
void dt_draw(dtable_t *t, int y0, bool focused);
int dt_key(dtable_t *t, ev_t e, int y0, void (*redraw)(void));
// Ligne complète (aucune valeur manquante) ?
bool dt_row_ok(const series_t *s, int i);

/* ---------- repère ---------- */

typedef struct {
  double xmin, xmax, ymin, ymax;
  int y0, y1;  // zone de tracé (toute la largeur)
} plot_t;

double pl_step(double range, double target);
int pl_x(const plot_t *p, double x);
int pl_y(const plot_t *p, double y);
double pl_xv(const plot_t *p, int px);
// Encadre [lo, hi] avec une marge relative ; élargit un intervalle nul
void pl_fit(double lo, double hi, double margin, double *a, double *b);
// Fond, quadrillage, axes et graduations
void pl_frame(const plot_t *p, bool grid);
// Courbe d'une fonction f(ctx, x)
void pl_curve(const plot_t *p, double (*f)(void *, double), void *ctx, color_t c);
// Point marqué (disque de rayon r)
void pl_dot(int x, int y, int r, color_t c);
// Bandeau d'information sous le repère
void pl_banner(int y, const char *left, const char *right, color_t fg);

#endif
