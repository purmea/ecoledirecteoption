// Lyra : application Éléments (tableau périodique et fiche de chaque élément).
#include "compat.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "editor.h"
#include "elements.h"
#include "lyra.h"
#include "widgets.h"
#include "work.h"

typedef struct {
  int z;  // élément choisi (1 à 118)
  int screen;  // 0 : tableau, 1 : fiche
  int dsel, dtop;
  bool init;
} elem_state_t;
#define ES ((elem_state_t *)g_app.c)

#define NFAM 11
static const char *const FAMILIES[NFAM] = {
    "M" E_AIGU "taux alcalins", "M" E_AIGU "taux alcalino-terreux", "M" E_AIGU "taux de transition",
    "M" E_AIGU "taux pauvres", "M" E_AIGU "tallo\xc3\xaf" "des", "Non-m" E_AIGU "taux", "Halog" E_GRAVE "nes",
    "Gaz nobles", "Lanthanides", "Actinides", "Famille inconnue"};
static const color_t FCOLOR[NFAM] = {
    RGB(0xf9, 0xc4, 0xb0), RGB(0xfd, 0xe1, 0xa6), RGB(0xf4, 0xcd, 0xd8), RGB(0xcf, 0xd8, 0xdc),
    RGB(0xc4, 0xe6, 0xd4), RGB(0xd5, 0xee, 0xb0), RGB(0xff, 0xf0, 0xa8), RGB(0xc9, 0xe2, 0xf6),
    RGB(0xe1, 0xd4, 0xf5), RGB(0xf0, 0xd0, 0xea), RGB(0xe9, 0xed, 0xf1)};
// Teinte plus soutenue de chaque famille (texte et liseré)
static const color_t FDARK[NFAM] = {
    RGB(0xb8, 0x4a, 0x2a), RGB(0x9a, 0x6a, 0x00), RGB(0xa8, 0x3a, 0x5e), RGB(0x4e, 0x60, 0x6b),
    RGB(0x1e, 0x7a, 0x52), RGB(0x4a, 0x7a, 0x12), RGB(0x8a, 0x70, 0x00), RGB(0x1f, 0x5f, 0x9a),
    RGB(0x5e, 0x3f, 0x9a), RGB(0x8e, 0x2f, 0x7e), C_MUTED};

#define NCOL 18
#define NROW 10
#define CELL 17
#define GX ((SCR_W - NCOL * CELL) / 2)
#define GY (SB_H + 4)
static uint8_t s_grid[NROW][NCOL];

static void redraw(void);
static void title(void) { status_bar(E_MAJ_AIGU "L" E_MAJ_AIGU "MENTS"); }

static const element_t *cur(void) { return &ELEMENTS[ES->z - 1]; }
static int fam(const element_t *e) { return e->family < NFAM ? e->family : NFAM - 1; }

static void build_grid(void) {
  memset(s_grid, 0, sizeof s_grid);
  for (int z = 1; z <= NELEM; z++) {
    const element_t *e = &ELEMENTS[z - 1];
    if (e->row < NROW && e->col < NCOL) s_grid[e->row][e->col] = z;
  }
}

static int cell_y(int row) { return GY + row * CELL - (row >= 8 ? CELL - 5 : 0); }

/* ---------- tableau ---------- */

static void draw_cell(int row, int col, bool sel) {
  int z = s_grid[row][col], x = GX + col * CELL, y = cell_y(row);
  if (!z) {
    // emplacement des lanthanides et actinides dans le groupe 3
    if (col == 2 && (row == 5 || row == 6)) {
      color_t c = FCOLOR[row == 5 ? 8 : 9];
      fill(x, y, CELL - 1, CELL - 1, C_WHITE);
      for (int k = 0; k < CELL - 1; k += 3) {
        fill(x + k, y, 1, CELL - 1, c);
      }
    }
    return;
  }
  const element_t *e = &ELEMENTS[z - 1];
  int f = fam(e);
  fill(x, y, CELL - 1, CELL - 1, FCOLOR[f]);
  if (sel) {
    fill(x - 1, y - 1, CELL + 1, 2, C_INK);
    fill(x - 1, y + CELL - 2, CELL + 1, 2, C_INK);
    fill(x - 1, y - 1, 2, CELL + 1, C_INK);
    fill(x + CELL - 2, y - 1, 2, CELL + 1, C_INK);
  }
  int w = text_w(e->sym, false);
  ui_clip(x, y, CELL - 1, CELL - 1);
  text(e->sym, x + (CELL - 1 - w) / 2, y + 1, false, FDARK[f], FCOLOR[f]);
  ui_noclip();
}

static void draw_card(void) {
  // fiche résumée dans la zone vide en haut du tableau (colonnes 2 à 11, lignes 0 à 2)
  const element_t *e = cur();
  int f = fam(e);
  int x = GX + 2 * CELL + 2, y = GY, w = 10 * CELL - 4, h = 3 * CELL - 2;
  fill_round(x, y, w, h, 5, C_WHITE);
  fill_round(x + 3, y + 3, h - 6, h - 6, 4, FCOLOR[f]);
  int sq = h - 6;
  text_center(e->sym, x + 3 + sq / 2, y + 3 + (sq - FONT_LH) / 2 + 2, true, FDARK[f], FCOLOR[f]);
  char b[48], m[24];
  snprintf(b, sizeof b, "%d  %s", ES->z, e->name);
  text(b, x + sq + 10, y + 4, false, C_INK, C_WHITE);
  fmt_num(e->mass, m, 6);
  snprintf(b, sizeof b, "%s g/mol", m);
  text(b, x + sq + 10, y + 26, false, C_MUTED, C_WHITE);
}

static void draw_table(void) {
  fill(0, SB_H, SCR_W, SCR_H - SB_H, C_BG2);
  for (int r = 0; r < NROW; r++)
    for (int c = 0; c < NCOL; c++) draw_cell(r, c, s_grid[r][c] == ES->z);
  draw_card();
  const element_t *e = cur();
  int f = fam(e), y = SCR_H - 38;
  fill(0, y, SCR_W, 38, C_WHITE);
  fill(0, y, SCR_W, 1, C_LINE);
  fill_round(8, y + 5, 10, 10, 3, FCOLOR[f]);
  text(FAMILIES[f], 24, y + 2, false, FDARK[f], C_WHITE);
  text("OK : fiche   lettres ou chiffres : chercher", 8, y + 19, false, C_MUTED, C_WHITE);
}

static void move(int dr, int dc) {
  const element_t *e = cur();
  int r = e->row, c = e->col;
  if (dc) {
    for (int k = c + dc; k >= 0 && k < NCOL; k += dc)
      if (s_grid[r][k]) { ES->z = s_grid[r][k]; return; }
    return;
  }
  for (int rr = r + dr; rr >= 0 && rr < NROW; rr += dr) {
    int best = -1;
    for (int k = 0; k < NCOL; k++)
      if (s_grid[rr][k] && (best < 0 || abs(k - c) < abs(best - c))) best = k;
    if (best >= 0) { ES->z = s_grid[rr][best]; return; }
  }
}

/* ---------- recherche ---------- */

// Minuscule sans accent (pour comparer les noms)
static void plain(const char *s, char *out, int max) {
  int k = 0;
  while (*s && k < max - 1) {
    unsigned char c = (unsigned char)*s;
    if (c == 0xc3 && s[1]) {
      unsigned char d = (unsigned char)s[1];
      char r = (d >= 0xa8 && d <= 0xab) || (d >= 0x88 && d <= 0x8b) ? 'e'
             : (d >= 0xa0 && d <= 0xa5) || (d >= 0x80 && d <= 0x85) ? 'a'
             : (d >= 0xac && d <= 0xaf) ? 'i' : (d >= 0xb2 && d <= 0xb6) ? 'o'
             : (d >= 0xb9 && d <= 0xbc) ? 'u' : '?';
      out[k++] = r;
      s += 2;
      continue;
    }
    out[k++] = (c >= 'A' && c <= 'Z') ? c + 32 : c;
    s++;
  }
  out[k] = 0;
}

static void search(ev_t first) {
  editor_t tmp;
  ed_clear(&tmp);
  if (!ed_key(&tmp, first) || !tmp.len) return;
  char buf[32];
  strcpy(buf, tmp.buf);
  if (!edit_bottom("Chercher : ", buf, sizeof buf, redraw)) return;
  char q[32];
  plain(buf, q, sizeof q);
  while (q[0] == ' ') memmove(q, q + 1, strlen(q));
  if (!q[0]) return;
  if (q[0] >= '0' && q[0] <= '9') {
    int z = 0;
    for (const char *p = q; *p >= '0' && *p <= '9'; p++) z = z * 10 + (*p - '0');
    if (z >= 1 && z <= NELEM) { ES->z = z; return; }
  } else {
    char s[32];
    for (int z = 1; z <= NELEM; z++) {
      plain(ELEMENTS[z - 1].sym, s, sizeof s);
      if (!strcmp(s, q)) { ES->z = z; return; }
    }
    size_t n = strlen(q);
    for (int z = 1; z <= NELEM; z++) {
      plain(ELEMENTS[z - 1].name, s, sizeof s);
      if (!strncmp(s, q, n)) { ES->z = z; return; }
    }
  }
  message("Aucun " E_AIGU "l" E_AIGU "ment trouv" E_AIGU);
}

/* ---------- fiche ---------- */

#define NPROP 15

static void unit(float v, const char *u, int sig, char *out) {
  if (!isfinite(v)) { strcpy(out, "inconnu"); return; }
  char b[32];
  fmt_num(v, b, sig);
  snprintf(out, 64, "%s%s", b, u);
}

static void prop_row(int i, char *label, char *value, void *ctx) {
  (void)ctx;
  const element_t *e = cur();
  static const char *const L[NPROP] = {
      "Num" E_AIGU "ro atomique Z", "Masse molaire", "Configuration", E_MAJ_AIGU "lectron" E_AIGU "gativit" E_AIGU,
      "Groupe", "P" E_AIGU "riode", "Bloc", "Famille", E_MAJ_AIGU "tat " A_GRAVE " 20 \xc2\xb0" "C",
      "Fusion", E_MAJ_AIGU "bullition", "Masse volumique", "Rayon atomique", E_MAJ_AIGU "nergie d'ionisation",
      "Affinit" E_AIGU " " E_AIGU "lectronique"};
  strcpy(label, L[i]);
  switch (i) {
    case 0: snprintf(value, 64, "%d", ES->z); break;
    case 1: unit(e->mass, " g/mol", 7, value); break;
    case 2: strcpy(value, e->conf); break;
    case 3: unit(e->en, "", 3, value); if (!isfinite(e->en)) strcpy(value, "inconnue"); break;
    case 4: if (e->group) snprintf(value, 64, "%d", e->group); else strcpy(value, "aucun (bloc f)"); break;
    case 5: snprintf(value, 64, "%d", e->period); break;
    case 6: snprintf(value, 64, "%c", e->block); break;
    case 7: strcpy(value, FAMILIES[fam(e)]); break;
    case 8:
      if (isfinite(e->boil) && e->boil < 20) strcpy(value, "gaz");
      else if (isfinite(e->melt) && e->melt < 20) strcpy(value, "liquide");
      else if (isfinite(e->melt)) strcpy(value, "solide");
      else strcpy(value, "inconnu");
      break;
    case 9: unit(e->melt, " \xc2\xb0" "C", 5, value); break;
    case 10: unit(e->boil, " \xc2\xb0" "C", 5, value); break;
    case 11: unit(e->dens, " g/cm\xc2\xb3", 5, value); if (!isfinite(e->dens)) strcpy(value, "inconnue"); break;
    case 12: unit(e->radius, " pm", 4, value); break;
    case 13: unit(e->ion, " eV", 5, value); if (!isfinite(e->ion)) strcpy(value, "inconnue"); break;
    case 14: unit(e->aff, " eV", 5, value); if (!isfinite(e->aff)) strcpy(value, "inconnue"); break;
  }
}

static void draw_detail(void) {
  const element_t *e = cur();
  int f = fam(e);
  fill(0, SB_H, SCR_W, SCR_H - SB_H, C_BG2);
  int y = SB_H + 6;
  fill_round(6, y, SCR_W - 12, 48, 6, FCOLOR[f]);
  fill_round(12, y + 6, 36, 36, 5, C_WHITE);
  text_center(e->sym, 30, y + 15, true, FDARK[f], C_WHITE);
  char b[48];
  snprintf(b, sizeof b, "%s", e->name);
  text(b, 58, y + 5, true, C_INK, FCOLOR[f]);
  snprintf(b, sizeof b, "Z = %d   %s", ES->z, FAMILIES[f]);
  text(b, 58, y + 27, false, FDARK[f], FCOLOR[f]);
  list_draw(y + 54, SCR_H - 2, NPROP, ES->dsel, &ES->dtop, prop_row, NULL, false);
}

/* ---------- application ---------- */

static void redraw(void) {
  title();
  if (ES->screen == 0) draw_table();
  else draw_detail();
}

void app_elements(void) {
  if (!app_load("elements", sizeof(elem_state_t)) || !ES->init || ES->z < 1 || ES->z > NELEM) {
    memset(ES, 0, sizeof *ES);
    ES->init = true;
    ES->z = 1;
  }
  build_grid();
  redraw();
  for (;;) {
    ev_t e = next_event(-1);
    if (e == K_SHIFT || e == K_ALPHA || e == K_ALPHA_LOCK) { title(); continue; }
    if (ES->screen == 0) {
      if (e == K_LEFT) move(0, -1);
      else if (e == K_RIGHT) move(0, 1);
      else if (e == K_UP) move(-1, 0);
      else if (e == K_DOWN) move(1, 0);
      else if (e == K_OK || e == K_EXE) { ES->screen = 1; ES->dsel = ES->dtop = 0; }
      else if (e == K_BACK) return;
      else search(e);
    } else {
      if (list_nav(e, NPROP, &ES->dsel)) {
      } else if (e == K_LEFT && ES->z > 1) ES->z--;
      else if (e == K_RIGHT && ES->z < NELEM) ES->z++;
      else if (e == K_BACK || e == K_OK || e == K_EXE) ES->screen = 0;
    }
    redraw();
  }
}
