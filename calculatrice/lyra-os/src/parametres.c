// Lyra : application Paramètres.
#include "compat.h"
#include "lyra.h"
#include "plat.h"
#include "ui.h"

#define N 4

static void draw(int sel) {
  status_bar("PARAME" "\xcc\x80" "TRES");
  fill(0, SB_H, SCR_W, SCR_H - SB_H, C_BG2);
  static const char *const lum[6] = {"", "1 / 5", "2 / 5", "3 / 5", "4 / 5", "5 / 5"};
  const char *labels[N] = {"Unit\xc3\xa9 d'angle", "Format r\xc3\xa9sultat", "Luminosit\xc3\xa9", "\xc3\x80 propos"};
  const char *values[N] = {g_settings.deg ? "Degr\xc3\xa9s" : "Radians",
                           g_settings.decimal ? "D\xc3\xa9" "cimal" : "Exact et d\xc3\xa9" "cimal",
                           lum[g_settings.brightness], ""};
  int y = SB_H + 10, rh = 30;
  fill_round(6, y - 1, SCR_W - 12, N * rh + 2, 6, C_LINE);
  for (int i = 0; i < N; i++, y += rh) {
    bool s = i == sel;
    color_t bg = s ? C_ACC_L : C_WHITE;
    fill(7, y, SCR_W - 14, rh - 1, bg);
    if (s) fill(7, y, 3, rh - 1, C_ACC);
    text(labels[i], 16, y + 6, true, C_INK, bg);
    text_right(values[i], SCR_W - 26, y + 8, false, s ? C_ACC_D : C_MUTED, bg);
    text(">", SCR_W - 20, y + 6, true, C_CORAL, bg);
  }
}

static void about(void) {
  status_bar("\xc3\x80 PROPOS");
  fill(0, SB_H, SCR_W, SCR_H - SB_H, C_WHITE);
  int y = SB_H + 14;
  text("Lyra", 16, y, true, C_INK, C_WHITE);
  text("Syst\xc3\xa8me original et non officiel", 16, y + 24, false, C_MUTED, C_WHITE);
  text("pour calculatrice NumWorks", 16, y + 38, false, C_MUTED, C_WHITE);
  text("Calculs : fractions, racines et \xcf\x80 exacts", 16, y + 62, false, C_INK, C_WHITE);
  text("Grapheur : 4 fonctions, z\xc3\xa9ros, extremums,", 16, y + 80, false, C_INK, C_WHITE);
  text("tableau de valeurs", 16, y + 96, false, C_INK, C_WHITE);
  text("Police : JetBrains Mono (SIL OFL 1.1)", 16, y + 120, false, C_MUTED, C_WHITE);
  text("Pas de mode examen. Pour retrouver le", 16, y + 144, false, C_MUTED, C_WHITE);
  text("syst\xc3\xa8me officiel : bouton RESET au dos.", 16, y + 158, false, C_MUTED, C_WHITE);
  text("Retour : revenir", 16, SCR_H - 22, false, C_ACC_D, C_WHITE);
  for (;;) {
    ev_t e = next_event(-1);
    if (e == K_BACK || e == K_OK || e == K_EXE || e == K_LEFT) return;
  }
}

void app_parametres(void) {
  int sel = 0;
  draw(sel);
  for (;;) {
    ev_t e = next_event(-1);
    if (e == K_UP && sel > 0) sel--;
    else if (e == K_DOWN && sel < N - 1) sel++;
    else if (e == K_BACK) return;
    else if (e == K_OK || e == K_EXE || e == K_RIGHT) {
      if (sel == 0) {
        static const char *const items[] = {"Radians", "Degre" "\xcc\x81" "s"};
        int c = menu("Unite" "\xcc\x81" " d'angle", items, 2, g_settings.deg ? 1 : 0);
        if (c >= 0) g_settings.deg = c == 1;
      } else if (sel == 1) {
        static const char *const items[] = {"Exact et de" "\xcc\x81" "cimal", "De" "\xcc\x81" "cimal"};
        int c = menu("Format re" "\xcc\x81" "sultat", items, 2, g_settings.decimal ? 1 : 0);
        if (c >= 0) g_settings.decimal = c == 1;
      } else if (sel == 2) {
        static const char *const items[] = {"1 (faible)", "2", "3", "4", "5 (forte)"};
        int c = menu("Luminosit\xc3\xa9", items, 5, g_settings.brightness - 1);
        if (c >= 0) plat_set_brightness(c + 1);
      } else {
        about();
      }
      plat_save("reglages", "lyr", &g_settings, sizeof g_settings);
    }
    draw(sel);
  }
}
