// Lyra : écran d'accueil et démarrage du système.
#include "compat.h"
#include <setjmp.h>

#include "lyra.h"
#include "plat.h"
#include "res.h"
#include "ui.h"
#include "work.h"

settings_t g_settings = SETTINGS_DEFAULT;
extern jmp_buf g_home_jmp;

typedef struct {
  const char *name;
  void (*run)(void);
} app_t;

static const app_t APPS[12] = {
    {"Calculs", app_calculs},
    {"Grapheur", app_grapheur},
    {"Python", app_python},
    {"Statistiques", app_stats},
    {"Probabilit\xc3\xa9s", app_probas},
    {"\xc3\x89quations", app_equations},
    {"Suites", app_suites},
    {"R\xc3\xa9gressions", app_regressions},
    {"\xc3\x89l\xc3\xa9ments", app_elements},
    {"Inf\xc3\xa9rence", app_inference},
    {"Finance", app_finance},
    {"Param\xc3\xa8tres", app_parametres},
};
#define NAPPS 12
#define COLS 3
#define ROWS ((NAPPS + COLS - 1) / COLS)
#define ROW_H 104                 // case d'une application : 104 × 104
#define HOME_Y SB_H               // haut de la première rangée visible
#define CELL_W 104
#define HOME_X 4
#define HOME_H (SCR_H - SB_H)     // zone sous la barre d'état

#define HOME_BG C_WHITE

static int s_top = 0;  // première rangée visible

// Nom de l'application ; celle choisie est sur un rectangle jaune à angles droits
static void draw_label(int i, int cx, int y, bool s) {
  const char *name = APPS[i].name;
  int w = text_w(name, false);
  int x = cx - w / 2;
  if (s) {
    fill(x - 4, y - 1, w + 8, FONT_SH + 2, C_ACC);
    text(name, x, y, false, C_INK, C_ACC);
  } else {
    text(name, x, y, false, C_INK, HOME_BG);
  }
}

static void draw_home(int sel) {
  status_bar("APPLICATIONS");
  ui_clip(0, SB_H, SCR_W, HOME_H);
  fill(0, SB_H, SCR_W, HOME_H, HOME_BG);
  for (int i = 0; i < NAPPS; i++) {
    int col = i % COLS, row = i / COLS - s_top;
    int cx = HOME_X + col * CELL_W + CELL_W / 2, y = HOME_Y + row * ROW_H;
    if (y >= SCR_H || y + ROW_H <= SB_H) continue;
    // icône à 22 points du haut de la case, nom en bas de la case
    blit(cx - ICON_W / 2, y + 22, ICON_W, ICON_W, ICONS[i].color, ICONS[i].alpha);
    draw_label(i, cx, y + ROW_H - FONT_SH - 1, i == sel);
  }
  // barre de défilement à droite
  int th = HOME_H - 24, ty = SB_H + 12;
  int bh = th * 2 / ROWS, by = ty + (th - bh) * s_top / (ROWS - 2);
  fill(SCR_W - 5, ty, 2, th, C_LINE);
  fill(SCR_W - 5, by, 2, bh, C_MUTED);
  ui_noclip();
}

// Titre en majuscules (lettres ASCII et accentuées latines)
static void upper(const char *s, char *out, int n) {
  int k = 0;
  while (*s && k < n - 3) {
    unsigned char c = (unsigned char)*s;
    if (c == 0xC3 && (unsigned char)s[1] >= 0xA0 && (unsigned char)s[1] <= 0xBE) {
      out[k++] = (char)0xC3;
      out[k++] = (char)((unsigned char)s[1] - 0x20);
      s += 2;
      continue;
    }
    out[k++] = (c >= 'a' && c <= 'z') ? (char)(c - 32) : (char)c;
    s++;
  }
  out[k] = 0;
}

void app_bientot(const char *name) {
  char title[40];
  upper(name, title, sizeof title);
  status_bar(title);
  fill(0, SB_H, SCR_W, SCR_H - SB_H, C_WHITE);
  text_center(name, SCR_W / 2, 80, true, C_INK, C_WHITE);
  text_center("Cette application arrive dans", SCR_W / 2, 112, false, C_MUTED, C_WHITE);
  text_center("une prochaine version de Lyra.", SCR_W / 2, 128, false, C_MUTED, C_WHITE);
  text_center("Retour : revenir \xc3\xa0 l'accueil", SCR_W / 2, SCR_H - 26, false, C_ACC_D, C_WHITE);
  for (;;) {
    ev_t e = next_event(-1);
    if (e == K_BACK || e == K_OK || e == K_EXE) return;
  }
}

void lyra_main(void) {
  static int sel = 0;
  static bool started = false;
  if (!started) {
    started = true;
    settings_t s;
    // un fichier d'une version précédente est ignoré (réglages par défaut)
    if (plat_load("reglages", "lyr", &s, sizeof s) == sizeof s && s.version == LYRA_SETTINGS_V) g_settings = s;
    plat_set_brightness(g_settings.brightness);
    plat_led(g_settings.led);
  }
  // Touche maison : on revient ici depuis n'importe quel écran
  if (setjmp(g_home_jmp) == 2) {  // fin demandée (simulateur)
    app_leave();
    return;
  }
  app_leave();
  ui_end_direct();
  ui_noclip();
  for (;;) {
    // deux rangées entières visibles : on fait défiler pour garder le choix à l'écran
    int row = sel / COLS;
    if (row < s_top) s_top = row;
    if (row > s_top + 1) s_top = row - 1;
    draw_home(sel);
    ev_t e = next_event(-1);
    // aux bords, la sélection s'arrête (pas de retour au début)
    if (e == K_LEFT) { if (sel > 0) sel--; }
    else if (e == K_RIGHT) { if (sel < NAPPS - 1) sel++; }
    else if (e == K_DOWN) { if (sel + COLS < NAPPS) sel += COLS; }
    else if (e == K_UP) { if (sel >= COLS) sel -= COLS; }
    else if (e == K_OK || e == K_EXE) {
      if (APPS[sel].run) APPS[sel].run();
      else app_bientot(APPS[sel].name);
      app_leave();
      ui_end_direct();
      ui_noclip();
    }
  }
}
