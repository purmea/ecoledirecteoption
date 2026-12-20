// Lyra : application Paramètres (mêmes rubriques que le système de base, sans mode examen).
#include "compat.h"
#include "lyra.h"
#include "plat.h"
#include "ui.h"

enum {
  R_ANGLE, R_DISPLAY, R_EDITION, R_COMPLEX, R_BRIGHT, R_SLEEP, R_ACCESS, R_PYFONT,
  R_LANG, R_COUNTRY, R_ABOUT, R_RESET, NROWS
};

static const char *const LABELS[NROWS] = {
    "Unit" E_AIGU " d'angle", "Format r" E_AIGU "sultat", "Format " E_AIGU "criture",
    "Forme complexe", "Luminosit" E_AIGU, "Mise en veille", "Accessibilit" E_AIGU,
    "Police Python", "Langue", "Pays", A_GRAVE_MAJ " propos", "Restaurer la calculatrice"};

static const char *const ANGLES[3] = {"Radians", "Degr" E_AIGU "s", "Grades"};
static const char *const DISPLAYS[3] = {"D" E_AIGU "cimal", "Scientifique", "Ing" E_AIGU "nieur"};
static const char *const EDITIONS[2] = {"Naturelle", "En ligne"};
static const char *const COMPLEXES[3] = {"R" E_AIGU "el", "Alg" E_AIGU "brique", "Exponentielle"};
static const char *const SLEEPS[4] = {"30 secondes", "1 minute", "2 minutes", "5 minutes"};
static const char *const PYFONTS[2] = {"Grande", "Petite"};
static const char *const COUNTRIES[] = {
    "France", "Belgique", "Suisse", "Luxembourg", "Canada", "Maroc", "Alg" E_AIGU "rie",
    "Tunisie", "S" E_AIGU "n" E_AIGU "gal", "C" "\xc3\xb4" "te d'Ivoire", "Autre pays"};
#define NCOUNTRIES ((int)(sizeof COUNTRIES / sizeof COUNTRIES[0]))

#define ROW_H 34
#define MARGIN 10
#define GAP 14
#define GAP2 3

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* Liste au style des réglages : cases blanches bordées sur fond clair,
 * libellé en grand et noir, valeur en petit et gris foncé, petite flèche
 * jaune. gap : indice après lequel un espace sépare deux groupes. */
typedef struct {
  const char *const *labels;
  const char *(*value)(int i, char *b);
  int n, gap, check, slider;
  bool chevron;
  int gap2;  // second groupe (petit espace), -1 sinon
} list_t;

static int row_y(const list_t *L, int i) {
  return MARGIN + i * ROW_H + (L->gap >= 0 && i > L->gap ? GAP : 0) +
         (L->gap2 >= 0 && i > L->gap2 ? GAP2 : 0);
}

static void draw_list(const list_t *L, int sel, int *scroll) {
  int area = SCR_H - SB_H;
  int total = row_y(L, L->n - 1) + ROW_H + MARGIN;
  int sy = row_y(L, sel);
  if (sy - MARGIN < *scroll) *scroll = sy - MARGIN - (L->gap >= 0 && sel == L->gap + 1 ? GAP : 0);
  if (sy + ROW_H + MARGIN > *scroll + area) *scroll = sy + ROW_H + MARGIN - area;
  if (*scroll > total - area) *scroll = total - area;
  if (*scroll < 0) *scroll = 0;
  fill(0, SB_H, SCR_W, area, C_BG2);
  ui_clip(0, SB_H, SCR_W, area);
  char b[40];
  for (int i = 0; i < L->n; i++) {
    int y = SB_H + row_y(L, i) - *scroll;
    if (y + ROW_H < SB_H || y > SCR_H) continue;
    bool s = i == sel;
    color_t bg = s ? C_SEL : C_WHITE;
    bool first = i == 0 || (L->gap >= 0 && i == L->gap + 1) || (L->gap2 >= 0 && i == L->gap2 + 1);
    if (first) fill(MARGIN, y - 1, SCR_W - 2 * MARGIN, 1, C_LINE);
    fill(MARGIN, y, 1, ROW_H, C_LINE);
    fill(SCR_W - MARGIN - 1, y, 1, ROW_H, C_LINE);
    fill(MARGIN, y + ROW_H - 1, SCR_W - 2 * MARGIN, 1, C_LINE);
    fill(MARGIN + 1, y, SCR_W - 2 * MARGIN - 2, ROW_H - 1, bg);
    int ty = y + (ROW_H - 1 - FONT_LH) / 2;
    text(L->labels[i], MARGIN + 10, ty, true, C_INK, bg);
    int rx = SCR_W - MARGIN - 10;
    if (L->chevron && i != L->slider && !(L->gap2 >= 0 && i > L->gap2)) {
      chevron_draw(rx - 5, y + ROW_H / 2);
      rx -= 13;
    }
    if (i == L->slider) {
      int bw = 90, bx = rx - bw, by = y + ROW_H / 2 - 2;
      int k = clampi(g_settings.brightness, 1, 10) * bw / 10;
      fill(bx, by, bw, 4, C_LINE);
      fill(bx, by, k, 4, C_ACC);
      fill_round(bx + k - 5, by - 4, 10, 12, 5, C_DARKG);
      continue;
    }
    if (i == L->check) {
      text("\xe2\x9c\x93", rx - FONT_SW, y + (ROW_H - 1 - FONT_SH) / 2, false, C_GRAYT, bg);
      continue;
    }
    const char *v = L->value ? L->value(i, b) : "";
    if (*v) text_right(v, rx, y + (ROW_H - 1 - FONT_SH) / 2, false, C_GRAYT, bg);
  }
  ui_noclip();
}

static const char *value(int r, char *b) {
  (void)b;
  switch (r) {
    case R_ANGLE: return ANGLES[clampi(g_settings.angle, 0, 2)];
    case R_DISPLAY: return DISPLAYS[clampi(g_settings.display, 0, 2)];
    case R_EDITION: return EDITIONS[g_settings.linear ? 1 : 0];
    case R_COMPLEX: return COMPLEXES[clampi(g_settings.complex, 0, 2)];
    case R_SLEEP: return SLEEPS[clampi(g_settings.sleep, 0, 3)];
    case R_ACCESS: return g_settings.dark ? "Mode sombre" : "";
    case R_PYFONT: return PYFONTS[g_settings.py_small ? 1 : 0];
    case R_LANG: return "Fran" "\xc3\xa7" "ais";
    case R_COUNTRY: return COUNTRIES[clampi(g_settings.country, 0, NCOUNTRIES - 1)];
    default: return "";
  }
}

static void draw(int sel, int *scroll) {
  status_bar("PARAM" E_MAJ_GRAVE "TRES");
  list_t L = {LABELS, value, NROWS, R_COMPLEX, -1, R_BRIGHT, true, R_ABOUT};
  draw_list(&L, sel, scroll);
}

/* Rubrique ouverte en pleine page : liste des choix, le choix actuel est
 * coché. Renvoie le choix, ou -1 avec retour. */
static int page(const char *title, const char *const *items, int n, int cur) {
  (void)title;
  int sel = cur >= 0 && cur < n ? cur : 0, scroll = 0;
  for (;;) {
    status_bar("PARAM" E_MAJ_GRAVE "TRES");
    list_t L = {items, 0, n, -1, cur, -1, true, -1};
    draw_list(&L, sel, &scroll);
    ev_t e = next_event(-1);
    if (e == K_UP && sel > 0) sel--;
    else if (e == K_DOWN && sel < n - 1) sel++;
    else if (e == K_OK || e == K_EXE || e == K_RIGHT) return sel;
    else if (e == K_BACK || e == K_LEFT) return -1;
  }
}

static const char *about_value(int i, char *b) {
  (void)b;
  return plat_info(i);
}

static void about(void) {
  static const char *const labels[3] = {"Version du logiciel", "Num" E_AIGU "ro de s" E_AIGU "rie", "FCC ID"};
  int sel = 0, scroll = 0;
  for (;;) {
    status_bar("PARAM" E_MAJ_GRAVE "TRES");
    list_t L = {labels, about_value, 3, -1, -1, -1, false, -1};
    draw_list(&L, sel, &scroll);
    ev_t e = next_event(-1);
    if (e == K_UP && sel > 0) sel--;
    else if (e == K_DOWN && sel < 2) sel++;
    else if (e == K_BACK || e == K_LEFT) return;
  }
}

// Efface toutes les données de Lyra (calculs, fonctions, listes, scripts…)
static void reset_all(void) {
  static const char *const items[2] = {"Annuler", "Restaurer"};
  if (alert("Toutes les donn" E_AIGU "es\nseront effac" E_AIGU "es.\nContinuer ?", items, 2, 0) != 1) return;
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
  int sel = 0, scroll = 0;
  for (;;) {
    draw(sel, &scroll);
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
