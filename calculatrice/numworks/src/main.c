// Lyra pour NumWorks : point d'entrée et écran d'accueil.
#include <math.h>

#include "lyra.h"
#include "ui.h"

const char eadk_app_name[] __attribute__((section(".rodata.eadk_app_name"))) = "Lyra";
const uint32_t eadk_api_level __attribute__((section(".rodata.eadk_api_level"))) = 0;

settings_t g_settings = {false, false};

typedef struct {
  const char *name;
  void (*run)(void);
} app_t;

static const app_t APPS[] = {
    {"Calculs", app_calculs},
    {"Grapheur", app_grapheur},
    {"Parame" "\xcc\x80" "tres", app_parametres},
};
#define NAPPS ((int)(sizeof(APPS) / sizeof(APPS[0])))

#define ICON 56

static void bar(int x, int y, int w, int h) { fill(x, y, w, h, C_INK); }

static void thick_line(int x0, int y0, int x1, int y1) {
  for (int d = -1; d <= 1; d++) {
    line(x0 + d, y0, x1 + d, y1, C_INK);
  }
}

// Calculs : tuile coupée en 4 (+, −, ×, = sur la case jaune)
static void icon_calculs(int x, int y) {
  fill_round(x, y, ICON, ICON, 13, C_LINE);
  fill_round(x + 1, y + 1, ICON - 2, ICON - 2, 12, C_WHITE);
  int h = ICON / 2;
  ui_clip(x + 1, y + h, h - 1, h - 1);
  fill_round(x + 1, y + 1, ICON - 2, ICON - 2, 12, C_ACC);
  ui_noclip();
  fill(x + h - 1, y + 1, 2, ICON - 2, C_LINE);
  fill(x + 1, y + h - 1, ICON - 2, 2, C_LINE);
  int c1 = x + h / 2, c2 = x + h + h / 2, r1 = y + h / 2, r2 = y + h + h / 2;
  bar(c1 - 7, r1 - 1, 15, 3);  // +
  bar(c1 - 1, r1 - 7, 3, 15);
  bar(c2 - 7, r1 - 1, 15, 3);  // −
  thick_line(c2 - 5, r2 - 5, c2 + 5, r2 + 5);  // ×
  thick_line(c2 + 5, r2 - 5, c2 - 5, r2 + 5);
  bar(c1 - 7, r2 - 5, 15, 3);  // =
  bar(c1 - 7, r2 + 3, 15, 3);
}

// Grapheur : une courbe sur un quadrillage
static void icon_grapheur(int x, int y) {
  fill_round(x, y, ICON, ICON, 13, C_LINE);
  fill_round(x + 1, y + 1, ICON - 2, ICON - 2, 12, C_WHITE);
  for (int k = 1; k < 7; k++) {
    int p = 4 + k * 7;
    fill(x + p, y + 5, 1, ICON - 10, C_GRID);
    fill(x + 5, y + p, ICON - 10, 1, C_GRID);
  }
  fill(x + ICON / 2, y + 5, 1, ICON - 10, C_AXIS);
  fill(x + 5, y + ICON / 2, ICON - 10, 1, C_AXIS);
  int prev = 0;
  for (int i = 0; i <= 44; i++) {
    double t = (i - 22) / 22.0;
    int yy = y + ICON / 2 - (int)lround(16 * sin(t * 3.3) + 4 * t);
    int xx = x + 6 + i;
    if (i > 0) {
      int a = yy < prev ? yy : prev, b = yy < prev ? prev : yy;
      fill(xx, a, 2, b - a + 3, C_INDIGO);
    }
    prev = yy;
  }
}

// Paramètres : curseurs de réglage
static void icon_parametres(int x, int y) {
  color_t bgc = RGB(0x3b, 0x46, 0x56);
  fill_round(x, y, ICON, ICON, 13, bgc);
  int ks[3] = {34, 18, 28};
  for (int i = 0; i < 3; i++) {
    int yy = y + 15 + i * 13;
    fill_round(x + 11, yy - 1, ICON - 22, 3, 1, RGB(0x8d, 0x99, 0xa8));
    fill_round(x + ks[i] - 5, yy - 5, 11, 11, 5, i == 1 ? C_ACC : C_WHITE);
  }
}

static void draw_home(int sel) {
  status_bar("LYRA");
  fill(0, SB_H, SCR_W, SCR_H - SB_H, RGB(0xf3, 0xf5, 0xf8));
  int cw = SCR_W / 3;
  for (int i = 0; i < NAPPS; i++) {
    int col = i % 3, row = i / 3;
    int cx = col * cw + cw / 2, y = SB_H + 14 + row * 104;
    int ix = cx - ICON / 2;
    if (i == 0) icon_calculs(ix, y);
    else if (i == 1) icon_grapheur(ix, y);
    else icon_parametres(ix, y);
    bool s = i == sel;
    int w = text_w(APPS[i].name, false) + 14;
    color_t bg = s ? C_ACC : RGB(0xf3, 0xf5, 0xf8);
    fill_round(cx - w / 2, y + ICON + 8, w, 18, 9, bg);
    text_center(APPS[i].name, cx, y + ICON + 10, false, C_INK, bg);
  }
  text_center("OK : ouvrir   Retour : quitter Lyra", SCR_W / 2, SCR_H - 22, false, C_MUTED, RGB(0xf3, 0xf5, 0xf8));
}

int main(int argc, char *argv[]) {
  (void)argc;
  (void)argv;
  int sel = 0;
  draw_home(sel);
  for (;;) {
    eadk_event_t e = next_event(-1);
    if (e == eadk_event_left && sel > 0) sel--;
    else if (e == eadk_event_right && sel < NAPPS - 1) sel++;
    else if (e == eadk_event_down && sel + 3 < NAPPS) sel += 3;
    else if (e == eadk_event_up && sel >= 3) sel -= 3;
    else if (e == eadk_event_ok || e == eadk_event_exe) {
      APPS[sel].run();
    } else if (e == eadk_event_back) {
      return 0;
    }
    draw_home(sel);
  }
}
