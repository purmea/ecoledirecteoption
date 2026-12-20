// Lyra : application Paramètres (mêmes rubriques que le système de base, sans mode examen).
#include "compat.h"
#include "lyra.h"
#include "plat.h"
#include "ui.h"

enum {
  R_ANGLE, R_DISPLAY, R_EDITION, R_COMPLEX, R_BRIGHT, R_LED, R_SLEEP, R_ACCESS, R_PYFONT,
  R_LANG, R_COUNTRY, R_ABOUT, R_RESET, NROWS
};

static const char *const LABELS[NROWS] = {
    "Unit" E_AIGU " d'angle", "Format r" E_AIGU "sultat", "Format " E_AIGU "criture",
    "Forme complexe", "Luminosit" E_AIGU, "LED", "Mise en veille", "Accessibilit" E_AIGU,
    "Police Python", "Langue", "Pays", A_GRAVE_MAJ " propos", "Restaurer la calculatrice"};

static const char *const ANGLES[3] = {"Radians", "Degr" E_AIGU "s", "Grades"};
static const char *const DISPLAYS[3] = {"D" E_AIGU "cimal", "Scientifique", "Ing" E_AIGU "nieur"};
static const char *const EDITIONS[2] = {"Naturelle", "En ligne"};
static const char *const COMPLEXES[3] = {"R" E_AIGU "el", "Alg" E_AIGU "brique", "Exponentielle"};
static const char *const SLEEPS[4] = {"30 secondes", "1 minute", "2 minutes", "5 minutes"};
static const char *const LEDS[5] = {"\xc3\x89teinte", "Bleue", "Violette", "Blanche", "Cyan"};
static const char *const PYFONTS[2] = {"Grande", "Petite"};
static const char *const COUNTRIES[] = {
    "France", "Belgique", "Suisse", "Luxembourg", "Canada", "Maroc", "Alg" E_AIGU "rie",
    "Tunisie", "S" E_AIGU "n" E_AIGU "gal", "C" "\xc3\xb4" "te d'Ivoire", "Autre pays"};
#define NCOUNTRIES ((int)(sizeof COUNTRIES / sizeof COUNTRIES[0]))

#define ROW_H 26
#define LIST_Y (SB_H + 8)
#define VISIBLE 8

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static const char *value(int r, char *b) {
  switch (r) {
    case R_ANGLE: return ANGLES[clampi(g_settings.angle, 0, 2)];
    case R_DISPLAY: return DISPLAYS[clampi(g_settings.display, 0, 2)];
    case R_EDITION: return EDITIONS[g_settings.linear ? 1 : 0];
    case R_COMPLEX: return COMPLEXES[clampi(g_settings.complex, 0, 2)];
    case R_LED: return LEDS[clampi(g_settings.led, 0, 4)];
    case R_SLEEP: return SLEEPS[clampi(g_settings.sleep, 0, 3)];
    case R_ACCESS: return g_settings.dark ? "Mode sombre" : "";
    case R_PYFONT: return PYFONTS[g_settings.py_small ? 1 : 0];
    case R_LANG: return "Fran" "\xc3\xa7" "ais";
    case R_COUNTRY: return COUNTRIES[clampi(g_settings.country, 0, NCOUNTRIES - 1)];
    default: return "";
  }
}

static void draw(int sel, int top) {
  status_bar("PARAM" E_MAJ_GRAVE "TRES");
  fill(0, SB_H, SCR_W, SCR_H - SB_H, C_BG2);
  int y = LIST_Y;
  fill(6, y - 1, SCR_W - 12, VISIBLE * ROW_H + 1, C_LINE);
  char b[24];
  for (int k = 0; k < VISIBLE && top + k < NROWS; k++, y += ROW_H) {
    int i = top + k;
    bool s = i == sel;
    color_t bg = s ? C_ACC_L : C_WHITE;
    fill(7, y, SCR_W - 14, ROW_H - 1, bg);
    if (s) fill(7, y, 3, ROW_H - 1, C_ACC);
    text(LABELS[i], 16, y + 6, false, C_INK, bg);
    if (i == R_BRIGHT) {
      // curseur : flèches gauche et droite
      int bx = SCR_W - 132, bw = 110, by = y + ROW_H / 2 - 2;
      int k = clampi(g_settings.brightness, 1, 10) * bw / 10;
      fill(bx, by, bw, 4, C_LINE);
      fill(bx, by, k, 4, C_ACC);
      fill_round(bx + k - 6, by - 5, 12, 14, 6, s ? C_ACC_D : C_MUTED);
      continue;
    }
    text_right(value(i, b), SCR_W - 28, y + 6, false, s ? C_ACC_D : C_MUTED, bg);
    text(">", SCR_W - 20, y + 6, false, C_CORAL, bg);
  }
  // barre de défilement
  int h = VISIBLE * ROW_H, bh = h * VISIBLE / NROWS;
  fill(SCR_W - 4, LIST_Y, 2, h, C_LINE);
  fill(SCR_W - 4, LIST_Y + (h - bh) * top / (NROWS - VISIBLE), 2, bh, C_MUTED);
}

#define PAGE_Y (SB_H + 26)
#define PAGE_VISIBLE 7

/* Rubrique ouverte en pleine page : liste des choix, le choix actuel est
 * coché. Renvoie le choix, ou -1 avec retour. */
static int page(const char *title, const char *const *items, int n, int cur) {
  int sel = cur >= 0 && cur < n ? cur : 0, top = 0;
  for (;;) {
    if (sel < top) top = sel;
    if (sel >= top + PAGE_VISIBLE) top = sel - PAGE_VISIBLE + 1;
    status_bar("PARAM" E_MAJ_GRAVE "TRES");
    fill(0, SB_H, SCR_W, SCR_H - SB_H, C_BG2);
    text(title, 12, SB_H + 6, false, C_MUTED, C_BG2);
    int vis = n < PAGE_VISIBLE ? n : PAGE_VISIBLE, y = PAGE_Y;
    fill(6, y - 1, SCR_W - 12, vis * ROW_H + 1, C_LINE);
    for (int k = 0; k < vis; k++, y += ROW_H) {
      int i = top + k;
      bool s = i == sel;
      color_t bg = s ? C_ACC_L : C_WHITE;
      fill(7, y, SCR_W - 14, ROW_H - 1, bg);
      if (s) fill(7, y, 3, ROW_H - 1, C_ACC);
      text(items[i], 16, y + 6, false, C_INK, bg);
      if (i == cur) text("\xe2\x9c\x93", SCR_W - 24, y + 6, false, C_ACC_D, bg);
    }
    if (n > PAGE_VISIBLE) {
      int h = vis * ROW_H, bh = h * PAGE_VISIBLE / n;
      fill(SCR_W - 4, PAGE_Y, 2, h, C_LINE);
      fill(SCR_W - 4, PAGE_Y + (h - bh) * top / (n - PAGE_VISIBLE), 2, bh, C_MUTED);
    }
    ev_t e = next_event(-1);
    if (e == K_UP && sel > 0) sel--;
    else if (e == K_DOWN && sel < n - 1) sel++;
    else if (e == K_OK || e == K_EXE || e == K_RIGHT) return sel;
    else if (e == K_BACK || e == K_LEFT) return -1;
  }
}

static void wait_back(void) {
  for (;;) {
    ev_t e = next_event(-1);
    if (e == K_BACK || e == K_OK || e == K_EXE || e == K_LEFT) return;
  }
}

static void about(void) {
  status_bar("PARAM" E_MAJ_GRAVE "TRES");
  fill(0, SB_H, SCR_W, SCR_H - SB_H, C_BG2);
  text(A_GRAVE_MAJ " propos", 12, SB_H + 6, false, C_MUTED, C_BG2);
  const char *labels[4] = {"Nom", "Num" E_AIGU "ro de s" E_AIGU "rie", "FCC ID", "Touche maison"};
  const char *values[4] = {"Lyra", plat_info(1), plat_info(2), plat_info(3)};
  int y = SB_H + 26;
  fill(6, y - 1, SCR_W - 12, 4 * ROW_H + 1, C_LINE);
  for (int i = 0; i < 4; i++, y += ROW_H) {
    fill(7, y, SCR_W - 14, ROW_H - 1, C_WHITE);
    text(labels[i], 16, y + 6, false, C_INK, C_WHITE);
    text_right(values[i], SCR_W - 16, y + 6, false, C_MUTED, C_WHITE);
  }
  y += 12;
  text("Police : Source Code Pro (SIL OFL 1.1)", 12, y, false, C_MUTED, C_BG2);
  text("MicroPython (licence MIT)", 12, y + 16, false, C_MUTED, C_BG2);
  text("Pour quitter Lyra : RESET au dos.", 12, y + 32, false, C_MUTED, C_BG2);
  wait_back();
}

// Efface toutes les données de Lyra (calculs, fonctions, listes, scripts…)
static void reset_all(void) {
  static const char *const items[2] = {"Annuler", "Tout effacer"};
  if (menu("Toutes les donn" E_AIGU "es seront effac" E_AIGU "es", items, 2, 0) != 1) return;
  static const char *const exts[2] = {"lyr", "py"};
  for (int k = 0; k < 2; k++) {
    char name[64];
    while (plat_count(exts[k]) > 0 && plat_name_at(exts[k], 0, name, sizeof name)) {
      if (!plat_remove(name, exts[k])) break;
    }
  }
  settings_t d = SETTINGS_DEFAULT;
  g_settings = d;
  plat_set_brightness(g_settings.brightness);
  plat_led(g_settings.led);
}

static void digits_menu(void) {
  static const char *const items[14] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14"};
  int c = page("Chiffres significatifs", items, 14, clampi(g_settings.digits, 1, 14) - 1);
  if (c >= 0) g_settings.digits = c + 1;
}

static void display_menu(void) {
  for (;;) {
    char last[40];
    snprintf(last, sizeof last, "Chiffres significatifs : %d", g_settings.digits);
    const char *items[4] = {DISPLAYS[0], DISPLAYS[1], DISPLAYS[2], last};
    int c = page("Format r" E_AIGU "sultat", items, 4, clampi(g_settings.display, 0, 2));
    if (c != 3) {
      if (c >= 0) g_settings.display = c;
      return;
    }
    digits_menu();
  }
}

static void choose(int r) {
  int c;
  switch (r) {
    case R_ANGLE:
      c = page(LABELS[r], ANGLES, 3, clampi(g_settings.angle, 0, 2));
      if (c >= 0) g_settings.angle = c;
      break;
    case R_DISPLAY: display_menu(); break;
    case R_EDITION:
      c = page(LABELS[r], EDITIONS, 2, g_settings.linear ? 1 : 0);
      if (c >= 0) g_settings.linear = c == 1;
      break;
    case R_COMPLEX: {
      static const char *const items[3] = {"R" E_AIGU "el", "Alg" E_AIGU "brique   a+ib", "Exponentielle   re^(i\xce\xb8)"};
      c = page(LABELS[r], items, 3, clampi(g_settings.complex, 0, 2));
      if (c >= 0) g_settings.complex = c;
      break;
    }
    case R_LED:
      c = page(LABELS[r], LEDS, 5, clampi(g_settings.led, 0, 4));
      if (c >= 0) {
        g_settings.led = c;
        plat_led(c);
      }
      break;
    case R_SLEEP:
      c = page(LABELS[r], SLEEPS, 4, clampi(g_settings.sleep, 0, 3));
      if (c >= 0) g_settings.sleep = c;
      break;
    case R_ACCESS: {
      static const char *const items[1] = {"Mode sombre"};
      c = page(LABELS[r], items, 1, g_settings.dark ? 0 : -1);
      if (c == 0) g_settings.dark = !g_settings.dark;
      ui_refresh_screen();
      break;
    }
    case R_PYFONT:
      c = page(LABELS[r], PYFONTS, 2, g_settings.py_small ? 1 : 0);
      if (c >= 0) g_settings.py_small = c == 1;
      break;
    case R_LANG: {
      static const char *const items[1] = {"Fran" "\xc3\xa7" "ais"};
      page(LABELS[r], items, 1, 0);
      break;
    }
    case R_COUNTRY:
      c = page(LABELS[r], COUNTRIES, NCOUNTRIES, clampi(g_settings.country, 0, NCOUNTRIES - 1));
      if (c >= 0) g_settings.country = c;
      break;
    case R_ABOUT: about(); break;
    case R_RESET: reset_all(); break;
  }
}

void app_parametres(void) {
  int sel = 0, top = 0;
  for (;;) {
    if (sel < top) top = sel;
    if (sel >= top + VISIBLE) top = sel - VISIBLE + 1;
    draw(sel, top);
    ev_t e = next_event(-1);
    if (e == K_UP) { if (sel > 0) sel--; }
    else if (e == K_DOWN) { if (sel < NROWS - 1) sel++; }
    else if (e == K_BACK) return;
    else if (sel == R_BRIGHT && (e == K_LEFT || e == K_RIGHT)) {
      plat_set_brightness(clampi(g_settings.brightness + (e == K_RIGHT ? 1 : -1), 1, 10));
      plat_save("reglages", "lyr", &g_settings, sizeof g_settings);
    } else if (sel != R_BRIGHT && (e == K_OK || e == K_EXE || e == K_RIGHT)) {
      choose(sel);
      plat_save("reglages", "lyr", &g_settings, sizeof g_settings);
    }
  }
}
