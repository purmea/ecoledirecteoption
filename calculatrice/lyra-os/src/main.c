// Lyra : écran d'accueil et démarrage du système.
#include "compat.h"
#include <setjmp.h>

#include "lyra.h"
#include "plat.h"
#include "res.h"
#include "ui.h"
#include "work.h"

settings_t g_settings = {false, false, 4};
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
    {"Inf\xc3\xa9rence", app_inference},
    {"\xc3\x89quations", app_equations},
    {"Suites", app_suites},
    {"R\xc3\xa9gressions", app_regressions},
    {"\xc3\x89l\xc3\xa9ments", app_elements},
    {"Finance", app_finance},
    {"Param\xc3\xa8tres", app_parametres},
};
#define NAPPS 12
#define COLS 4

#define HOME_BG RGB(0xf3, 0xf5, 0xf8)

static void draw_label(int i, int cx, int y, bool s) {
  const char *name = APPS[i].name;
  int w = text_w(name, false);
  int x = cx - w / 2;
  if (x < 3) x = 3;
  if (x + w > SCR_W - 3) x = SCR_W - 3 - w;
  if (s) {
    fill_round(x - 3, y + 50, w + 6, 17, 8, C_ACC);
    text(name, x, y + 51, false, C_INK, C_ACC);
  } else {
    text(name, x, y + 51, false, C_MUTED, HOME_BG);
  }
}

static void draw_home(int sel) {
  status_bar("LYRA");
  fill(0, SB_H, SCR_W, SCR_H - SB_H, HOME_BG);
  int cw = SCR_W / COLS, rh = 72;
  for (int pass = 0; pass < 2; pass++) {
    for (int i = 0; i < NAPPS; i++) {
      bool s = i == sel;
      if (s != (pass == 1)) continue;  // la case choisie est dessinée en dernier
      int col = i % COLS, row = i / COLS;
      int cx = col * cw + cw / 2, y = SB_H + 6 + row * rh;
      if (s) fill_round(cx - 30, y - 2, 60, 52, 10, C_ACC_L);
      blit(cx - ICON_W / 2, y + 2, ICON_W, ICON_W, ICONS[i].color, ICONS[i].alpha);
      draw_label(i, cx, y, s);
    }
  }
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
    if (plat_load("reglages", "lyr", &s, sizeof s) == sizeof s) {
      g_settings = s;
      plat_set_brightness(s.brightness);
    }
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
    draw_home(sel);
    ev_t e = next_event(-1);
    if (e == K_LEFT) sel = (sel + NAPPS - 1) % NAPPS;
    else if (e == K_RIGHT) sel = (sel + 1) % NAPPS;
    else if (e == K_DOWN) sel = (sel + COLS) % NAPPS;
    else if (e == K_UP) sel = (sel + NAPPS - COLS) % NAPPS;
    else if (e == K_OK || e == K_EXE) {
      if (APPS[sel].run) APPS[sel].run();
      else app_bientot(APPS[sel].name);
      app_leave();
      ui_end_direct();
      ui_noclip();
    }
  }
}
