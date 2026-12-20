// Lyra : dessin à l'écran (couleurs, texte, formes, barre d'état, menus).
// Tout est dessiné dans une image de l'écran en mémoire, envoyée d'un bloc à
// l'afficheur avant chaque attente de touche : pas d'effet de vague.
#ifndef LYRA_UI_H
#define LYRA_UI_H

#include <stdbool.h>
#include <stdint.h>

#include "keys.h"

#define SCR_W 320
#define SCR_H 240
#define SB_H 18

typedef uint16_t color_t;
#define RGB(r, g, b) ((color_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

// Palette Lyra (accent jaune)
#define C_ACC RGB(0xff, 0xb7, 0x34)
#define C_ACC_S RGB(0xb7, 0x8a, 0x00)
#define C_ACC_D RGB(0x7a, 0x5a, 0x00)
#define C_ACC_L RGB(0xff, 0xeb, 0xc7)
#define C_ACC_LL RGB(0xff, 0xf8, 0xe2)
#define C_INK RGB(0x00, 0x00, 0x00)
#define C_MUTED RGB(0x8c, 0x8c, 0x8c)
#define C_LINE RGB(0xd9, 0xd9, 0xd9)
#define C_BG2 RGB(0xf7, 0xf9, 0xfa)
#define C_SEL RGB(0xd4, 0xd7, 0xe0)
#define C_DARKG RGB(0x33, 0x33, 0x33)
#define C_GRAYT RGB(0x7a, 0x7a, 0x7a)  // valeurs et titres secondaires
#define C_GRAYB RGB(0xa7, 0xa7, 0xa7)  // bordure des menus
#define C_WHITE RGB(0xff, 0xff, 0xff)
#define C_CORAL RGB(0xe8, 0x60, 0x4c)
#define C_INDIGO RGB(0x4c, 0x55, 0xc9)
#define C_GRID RGB(0xe9, 0xed, 0xf1)
#define C_AXIS RGB(0x9a, 0xa6, 0xb2)

// Lettres accentuées (les marques combinées « e » + « ́ » sont aussi acceptées)
#define E_AIGU "\xc3\xa9"
#define E_GRAVE "\xc3\xa8"
#define E_MAJ_AIGU "\xc3\x89"
#define A_GRAVE "\xc3\xa0"
#define E_ACIRC "\xc3\xaa"
#define A_GRAVE_MAJ "\xc3\x80"
#define E_MAJ_GRAVE "\xc3\x88"

#define FONT_LW 10
#define FONT_LH 18
#define FONT_SW 7
#define FONT_SH 14

typedef struct { int x, y, w, h; } rect_t;

void ui_clip(int x, int y, int w, int h);
void ui_noclip(void);
void fill(int x, int y, int w, int h, color_t c);
void fill_round(int x, int y, int w, int h, int r, color_t c);
void stroke_round(int x, int y, int w, int h, int r, color_t c, color_t inside);
void pixel(int x, int y, color_t c);
void line(int x0, int y0, int x1, int y1, color_t c);
int text_len(const char *s);              // nombre de caractères affichés
int text_w(const char *s, bool large);
void text(const char *s, int x, int y, bool large, color_t fg, color_t bg);
void text_center(const char *s, int cx, int y, bool large, color_t fg, color_t bg);
void text_right(const char *s, int rx, int y, bool large, color_t fg, color_t bg);

void blit(int x, int y, int w, int h, const uint16_t *px, const uint8_t *alpha);

// Barre d'état : unité d'angle et modificateurs à gauche, titre au centre, batterie à droite
void status_bar(const char *title);
// Chasse fixe (true) pour l'editeur, les expressions et Python ; renvoie l'etat precedent
bool text_mono(bool on);
extern int g_shift, g_alpha;   // indicateurs de modificateurs (pour l'affichage)

// Événements : renvoie l'événement suivant (EV_NONE à l'expiration du délai)
#define EV_NONE 0xFFFF
ev_t next_event(int timeout_ms);
void ui_flush(void);          // envoie à l'afficheur ce qui a changé
void ui_refresh_screen(void); // renvoie tout l'écran (après une mise en veille)
void ui_sleep(int ms);        // affiche puis attend

/* Mode direct (quand l'image de l'écran sert à autre chose, par exemple au
 * Python) : on dessine dans un petit rectangle `buf` puis on l'envoie. */
extern color_t g_fb[SCR_H][SCR_W];
void ui_begin_direct(void);
void ui_band(color_t *buf, int x, int y, int w, int h);
void ui_band_push(void);
// Dessine une zone d'un bloc (en mode direct : par morceaux, sans scintillement)
void ui_area(int x, int y, int w, int h, void (*draw)(void *), void *ctx);
void ui_end_direct(void);  // retour à l'image de l'écran (à redessiner)

// Menu déroulant bloquant : renvoie l'indice choisi ou -1
int menu(const char *title, const char *const *items, int n, int sel);
extern bool g_menu_sub;  // le prochain menu ouvre des sous-menus (flèches)
void chevron_draw(int x, int cy);
// Message bref en bas de l'écran
void toast(const char *msg);
int alert(const char *msg, const char *const *btns, int n, int sel);

// Onglets en haut de l'écran
void tabs(const char *const *names, int n, int sel, bool focused);

#endif
