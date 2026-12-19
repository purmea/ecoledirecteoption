// Lyra pour NumWorks : application Paramètres.
#include "lyra.h"
#include "ui.h"

static void draw(int sel) {
  status_bar("PARAME" "\xcc\x80" "TRES");
  fill(0, SB_H, SCR_W, SCR_H - SB_H, C_BG2);
  const char *labels[3] = {"Unite" "\xcc\x81" " d'angle", "Format re" "\xcc\x81" "sultat", "A" "\xcc\x80" " propos"};
  const char *values[3] = {g_settings.deg ? "Degre" "\xcc\x81" "s" : "Radians",
                           g_settings.decimal ? "De" "\xcc\x81" "cimal" : "Exact et de" "\xcc\x81" "cimal", ""};
  int y = SB_H + 10, rh = 30;
  fill_round(6, y - 1, SCR_W - 12, 3 * rh + 2, 6, C_LINE);
  for (int i = 0; i < 3; i++, y += rh) {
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
  status_bar("A" "\xcc\x80" " PROPOS");
  fill(0, SB_H, SCR_W, SCR_H - SB_H, C_WHITE);
  int y = SB_H + 16;
  text("Lyra", 16, y, true, C_INK, C_WHITE);
  text("Application externe non officielle", 16, y + 24, false, C_MUTED, C_WHITE);
  text("pour calculatrice NumWorks", 16, y + 38, false, C_MUTED, C_WHITE);
  text("Calculs : fractions, racines et \xcf\x80 exacts", 16, y + 60, false, C_INK, C_WHITE);
  text("Grapheur : 4 fonctions, ze" "\xcc\x81" "ros, extremums,", 16, y + 80, false, C_INK, C_WHITE);
  text("tableau de valeurs", 16, y + 98, false, C_INK, C_WHITE);
  text("Les donne" "\xcc\x81" "es sont perdues a" "\xcc\x80" " la sortie.", 16, y + 124, false, C_MUTED, C_WHITE);
  text("Retour : revenir", 16, SCR_H - 24, false, C_ACC_D, C_WHITE);
  for (;;) {
    eadk_event_t e = next_event(-1);
    if (e == eadk_event_back || e == eadk_event_ok || e == eadk_event_exe || e == eadk_event_left) return;
  }
}

void app_parametres(void) {
  int sel = 0;
  draw(sel);
  for (;;) {
    eadk_event_t e = next_event(-1);
    if (e == eadk_event_up && sel > 0) sel--;
    else if (e == eadk_event_down && sel < 2) sel++;
    else if (e == eadk_event_back) return;
    else if (e == eadk_event_ok || e == eadk_event_exe || e == eadk_event_right) {
      if (sel == 0) {
        static const char *const items[] = {"Radians", "Degre" "\xcc\x81" "s"};
        int c = menu("Unite" "\xcc\x81" " d'angle", items, 2, g_settings.deg ? 1 : 0);
        if (c >= 0) g_settings.deg = c == 1;
      } else if (sel == 1) {
        static const char *const items[] = {"Exact et de" "\xcc\x81" "cimal", "De" "\xcc\x81" "cimal"};
        int c = menu("Format re" "\xcc\x81" "sultat", items, 2, g_settings.decimal ? 1 : 0);
        if (c >= 0) g_settings.decimal = c == 1;
      } else {
        about();
      }
    }
    draw(sel);
  }
}
