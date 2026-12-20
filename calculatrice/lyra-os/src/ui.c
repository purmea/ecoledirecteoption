#include "compat.h"
#include "ui.h"

#include <setjmp.h>
#include <string.h>

#include "lyra.h"
#include "plat.h"
#include "res.h"
#include "work.h"

int g_shift = 0, g_alpha = 0;

/* Image de l'écran. Sur la calculatrice, elle occupe la zone de mémoire de
 * travail prévue par le système (section .bss.$poincare_pool). */
#ifdef PLATFORM_DEVICE
__attribute__((section(".bss.$poincare_pool"), used))
#endif
__attribute__((aligned(8))) color_t g_fb[SCR_H][SCR_W];

/* Zone de dessin : l'image entière de l'écran, ou (mode direct) un petit
 * rectangle dessiné puis envoyé aussitôt à l'afficheur. En mode direct sans
 * rectangle (s_buf nul), chaque tracé est envoyé aussitôt : l'image de
 * l'écran n'est pas utilisée et sa mémoire peut servir à autre chose. */
static color_t *s_buf = &g_fb[0][0];
static int s_bx = 0, s_by = 0, s_bw = SCR_W, s_bh = SCR_H;
static bool s_direct = false;
#define PX(x, y) s_buf[((y) - s_by) * s_bw + ((x) - s_bx)]

// Zone modifiée depuis le dernier envoi (lignes d_y0 à d_y1 exclue)
static int d_y0 = SCR_H, d_y1 = 0;
static inline void dirty(int y0, int y1) {
  if (y0 < 0) y0 = 0;
  if (y1 > SCR_H) y1 = SCR_H;
  if (y1 <= y0) return;
  if (y0 < d_y0) d_y0 = y0;
  if (y1 > d_y1) d_y1 = y1;
}

void ui_band(color_t *buf, int x, int y, int w, int h) {
  s_buf = buf;
  s_bx = x;
  s_by = y;
  s_bw = w;
  s_bh = h;
}

void ui_begin_direct(void) {
  s_direct = true;
  ui_band(NULL, 0, 0, SCR_W, SCR_H);
}

void ui_band_push(void) {
  if (!s_direct || !s_buf) return;
  plat_push(s_bx, s_by, s_bw, s_bh, s_buf);
  ui_band(NULL, 0, 0, SCR_W, SCR_H);
}

// Petit tampon pour les tracés envoyés aussitôt (mode direct sans rectangle)
static color_t s_tmp[720];

/* Zone dessinée d'un bloc. En mode direct sans rectangle, elle est dessinée
 * par morceaux dans la mémoire de travail puis envoyée : pas de scintillement. */
void ui_area(int x, int y, int w, int h, void (*draw)(void *), void *ctx) {
  if (!s_direct || s_buf || w <= 0) {
    draw(ctx);
    return;
  }
  int rows = (int)(WORK_SIZE / sizeof(color_t)) / w;
  for (int j = y; j < y + h; j += rows) {
    ui_band((color_t *)g_work.c, x, j, w, y + h - j < rows ? y + h - j : rows);
    draw(ctx);
    ui_band_push();
  }
}

void ui_end_direct(void) {
  if (!s_direct) return;
  s_direct = false;
  ui_band(&g_fb[0][0], 0, 0, SCR_W, SCR_H);
  d_y0 = 0;
  d_y1 = SCR_H;
}

void ui_flush(void) {
  if (s_direct || d_y1 <= d_y0) return;
  plat_vblank();
  plat_push(0, d_y0, SCR_W, d_y1 - d_y0, &g_fb[d_y0][0]);
  d_y0 = SCR_H;
  d_y1 = 0;
}

void ui_refresh_screen(void) {
  if (s_direct) return;
  d_y0 = 0;
  d_y1 = SCR_H;
  ui_flush();
}

void ui_sleep(int ms) {
  ui_flush();
  plat_msleep(ms);
}

static rect_t s_clip = {0, 0, SCR_W, SCR_H};

void ui_clip(int x, int y, int w, int h) {
  s_clip.x = x < 0 ? 0 : x;
  s_clip.y = y < 0 ? 0 : y;
  int r = x + w > SCR_W ? SCR_W : x + w, b = y + h > SCR_H ? SCR_H : y + h;
  s_clip.w = r - s_clip.x;
  s_clip.h = b - s_clip.y;
}
void ui_noclip(void) { s_clip = (rect_t){0, 0, SCR_W, SCR_H}; }

static inline bool visible(int x, int y) {
  return x >= s_clip.x && x < s_clip.x + s_clip.w && y >= s_clip.y && y < s_clip.y + s_clip.h &&
         x >= s_bx && x < s_bx + s_bw && y >= s_by && y < s_by + s_bh;
}

void fill(int x, int y, int w, int h, color_t c) {
  int x1 = x + w, y1 = y + h;
  if (x < s_clip.x) x = s_clip.x;
  if (y < s_clip.y) y = s_clip.y;
  if (x1 > s_clip.x + s_clip.w) x1 = s_clip.x + s_clip.w;
  if (y1 > s_clip.y + s_clip.h) y1 = s_clip.y + s_clip.h;
  if (x < s_bx) x = s_bx;
  if (y < s_by) y = s_by;
  if (x1 > s_bx + s_bw) x1 = s_bx + s_bw;
  if (y1 > s_by + s_bh) y1 = s_by + s_bh;
  if (x1 <= x || y1 <= y) return;
  if (!s_buf) {
    int w = x1 - x, rows = (int)(sizeof s_tmp / sizeof s_tmp[0]) / w;
    if (rows > y1 - y) rows = y1 - y;
    for (int i = 0; i < w * rows; i++) s_tmp[i] = c;
    for (int j = y; j < y1; j += rows) plat_push(x, j, w, y1 - j < rows ? y1 - j : rows, s_tmp);
    return;
  }
  dirty(y, y1);
  for (int j = y; j < y1; j++) {
    color_t *row = &PX(x, j);
    for (int i = x; i < x1; i++) *row++ = c;
  }
}

static inline color_t mix(color_t a, color_t b, int t, int tmax) {
  // a vers b, t/tmax
  int ra = a >> 11, ga = (a >> 5) & 63, ba = a & 31;
  int rb = b >> 11, gb = (b >> 5) & 63, bb = b & 31;
  int r = ra + (rb - ra) * t / tmax, g = ga + (gb - ga) * t / tmax, bl = ba + (bb - ba) * t / tmax;
  return (color_t)((r << 11) | (g << 5) | bl);
}

void blit(int x, int y, int w, int h, const uint16_t *px, const uint8_t *alpha) {
  if (!s_buf) {
    // par bandes : lecture de l'écran, tracé, envoi
    int rows = (int)(sizeof s_tmp / sizeof s_tmp[0]) / (w > 0 ? w : 1);
    if (rows < 1 || w > SCR_W) return;
    for (int j = 0; j < h; j += rows) {
      int bh = h - j < rows ? h - j : rows, by = y + j, bx = x, bw = w;
      if (bx < 0) { bw += bx; bx = 0; }
      if (bx + bw > SCR_W) bw = SCR_W - bx;
      if (by < 0 || by + bh > SCR_H || bw <= 0) continue;
      plat_pull(bx, by, bw, bh, s_tmp);
      ui_band(s_tmp, bx, by, bw, bh);
      blit(x, y, w, h, px, alpha);
      plat_push(bx, by, bw, bh, s_tmp);
      ui_band(NULL, 0, 0, SCR_W, SCR_H);
    }
    return;
  }
  for (int j = 0; j < h; j++) {
    int yy = y + j;
    if (yy < s_clip.y || yy >= s_clip.y + s_clip.h || yy < s_by || yy >= s_by + s_bh) continue;
    for (int i = 0; i < w; i++) {
      int xx = x + i;
      if (!visible(xx, yy)) continue;
      int a = alpha ? alpha[j * w + i] : 255;
      if (a == 0) continue;
      PX(xx, yy) = a == 255 ? px[j * w + i] : mix(PX(xx, yy), px[j * w + i], a, 255);
    }
    dirty(yy, yy + 1);
  }
}

void pixel(int x, int y, color_t c) { fill(x, y, 1, 1, c); }

// Retrait horizontal d'un coin arrondi à la ligne dy (0 = bord) pour un rayon r
static int corner_inset(int r, int dy) {
  if (dy >= r) return 0;
  int d = r - dy;  // distance au centre du cercle (en lignes)
  int k = 0;
  while ((r - k) * (r - k) + d * d > r * r + r) k++;
  return k;
}

void fill_round(int x, int y, int w, int h, int r, color_t c) {
  if (r * 2 > h) r = h / 2;
  if (r * 2 > w) r = w / 2;
  for (int i = 0; i < r; i++) {
    int in = corner_inset(r, i);
    fill(x + in, y + i, w - 2 * in, 1, c);
    fill(x + in, y + h - 1 - i, w - 2 * in, 1, c);
  }
  fill(x, y + r, w, h - 2 * r, c);
}

void stroke_round(int x, int y, int w, int h, int r, color_t c, color_t inside) {
  fill_round(x, y, w, h, r, c);
  fill_round(x + 1, y + 1, w - 2, h - 2, r > 1 ? r - 1 : 0, inside);
}

void line(int x0, int y0, int x1, int y1, color_t c) {
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
  int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    pixel(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

// Décode un caractère UTF-8 ; renvoie le nombre d'octets lus
static int utf8(const char *s, uint32_t *cp) {
  unsigned char c = (unsigned char)s[0];
  if (c < 0x80) { *cp = c; return 1; }
  if ((c & 0xE0) == 0xC0) { *cp = ((c & 0x1F) << 6) | (s[1] & 0x3F); return 2; }
  if ((c & 0xF0) == 0xE0) { *cp = ((c & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F); return 3; }
  *cp = ((c & 0x07) << 18) | ((s[1] & 0x3F) << 12) | ((s[2] & 0x3F) << 6) | (s[3] & 0x3F);
  return 4;
}

int text_len(const char *s) {
  int n = 0;
  while (*s) {
    uint32_t cp;
    s += utf8(s, &cp);
    if (cp < 0x300 || cp > 0x36F) n++;  // les marques combinées n'ont pas de largeur
  }
  return n;
}

// Écriture proportionnelle (1 point entre les lettres) ou à chasse fixe
static bool s_mono = false;
bool text_mono(bool on) {
  bool old = s_mono;
  s_mono = on;
  return old;
}

static int glyph_index(uint32_t cp);
// Première colonne et largeur du caractère (proportionnel)
static void metrics(uint32_t cp, bool large, int *left, int *w) {
  int i = glyph_index(cp);
  if (i < 0) i = glyph_index('?');
  uint8_t m = (large ? FONT_LM : FONT_SM)[i];
  if (cp == ' ' || cp == 0xA0) { *left = 0; *w = m & 15; return; }
  *left = m >> 4;
  *w = m & 15;
}

static uint32_t next_cp(const char **ps);

int text_w(const char *s, bool large) {
  if (s_mono) return text_len(s) * (large ? FONT_LW : FONT_SW);
  int w = 0;
  while (*s) {
    uint32_t cp = next_cp(&s);
    if (!cp) continue;
    int l, cw;
    metrics(cp, large, &l, &cw);
    w += cw + 1;
  }
  return w > 0 ? w - 1 : 0;
}

// Lettre accentuée équivalente à « base + marque combinée » (0 si aucune)
static uint32_t compose(uint32_t base, uint32_t mark) {
  static const char *const vowels = "AEIOUaeiouCcNnYy";
  // tables : grave, aigu, circonflexe, tilde, tréma (Latin-1), cédille
  static const uint16_t T[6][16] = {
      {0xC0, 0xC8, 0xCC, 0xD2, 0xD9, 0xE0, 0xE8, 0xEC, 0xF2, 0xF9, 0, 0, 0, 0, 0, 0},
      {0xC1, 0xC9, 0xCD, 0xD3, 0xDA, 0xE1, 0xE9, 0xED, 0xF3, 0xFA, 0, 0, 0, 0, 0xDD, 0xFD},
      {0xC2, 0xCA, 0xCE, 0xD4, 0xDB, 0xE2, 0xEA, 0xEE, 0xF4, 0xFB, 0, 0, 0, 0, 0, 0},
      {0xC3, 0, 0, 0xD5, 0, 0xE3, 0, 0, 0xF5, 0, 0, 0, 0xD1, 0xF1, 0, 0},
      {0xC4, 0xCB, 0xCF, 0xD6, 0xDC, 0xE4, 0xEB, 0xEF, 0xF6, 0xFC, 0, 0, 0, 0, 0x178, 0xFF},
      {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xC7, 0xE7, 0, 0, 0, 0},
  };
  int m = mark == 0x300 ? 0 : mark == 0x301 ? 1 : mark == 0x302 ? 2 : mark == 0x303 ? 3
        : mark == 0x308 ? 4 : mark == 0x327 ? 5 : -1;
  if (m < 0 || base > 0x7F) return 0;
  const char *p = strchr(vowels, (int)base);
  if (!p || !base) return 0;
  return T[m][p - vowels];
}

static int glyph_index(uint32_t cp) {
  int lo = 0, hi = FONT_COUNT - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    if (FONT_CODES[mid] == cp) return mid;
    if (FONT_CODES[mid] < cp) lo = mid + 1;
    else hi = mid - 1;
  }
  return -1;
}

static const uint8_t *glyph(uint32_t cp, bool large) {
  int i = glyph_index(cp);
  if (i < 0) return 0;
  int bytes = large ? (FONT_LW * FONT_LH + 1) / 2 : (FONT_SW * FONT_SH + 1) / 2;
  return (large ? FONT_L : FONT_S) + i * bytes;
}

// Caractère suivant (lettre + marque combinée réunies) ; 0 pour une marque isolée
static uint32_t next_cp(const char **ps) {
  uint32_t cp, nx = 0;
  *ps += utf8(*ps, &cp);
  if (cp >= 0x300 && cp <= 0x36F) return 0;
  if (**ps) {
    int k = utf8(*ps, &nx);
    if (nx >= 0x300 && nx <= 0x36F) {
      uint32_t c2 = compose(cp, nx);
      if (c2) cp = c2;
      *ps += k;
    }
  }
  return cp;
}

// Colonnes c0 à c0+w-1 du caractère, tracées à partir de x
static void draw_glyph(uint32_t cp, int x, int y, bool large, color_t fg, color_t bg, int c0, int w) {
  int gw = large ? FONT_LW : FONT_SW, h = large ? FONT_LH : FONT_SH;
  if (!s_buf) {
    // le caractère est tracé dans un petit tampon puis envoyé
    int x0 = x > s_clip.x ? x : s_clip.x, y0 = y > s_clip.y ? y : s_clip.y;
    int x1 = x + w < s_clip.x + s_clip.w ? x + w : s_clip.x + s_clip.w;
    int y1 = y + h < s_clip.y + s_clip.h ? y + h : s_clip.y + s_clip.h;
    if (x1 <= x0 || y1 <= y0) return;
    ui_band(s_tmp, x0, y0, x1 - x0, y1 - y0);
    draw_glyph(cp, x, y, large, fg, bg, c0, w);
    plat_push(x0, y0, x1 - x0, y1 - y0, s_tmp);
    ui_band(NULL, 0, 0, SCR_W, SCR_H);
    return;
  }
  fill(x, y, w, h, bg);
  const uint8_t *g = glyph(cp, large);
  if (!g) g = glyph('?', large);
  for (int j = 0; j < h; j++) {
    int yy = y + j;
    for (int i = 0; i < w; i++) {
      int k = j * gw + c0 + i;
      int a = (k & 1) ? (g[k >> 1] & 15) : (g[k >> 1] >> 4);
      if (!a) continue;
      int xx = x + i;
      if (!visible(xx, yy)) continue;
      PX(xx, yy) = a == 15 ? fg : mix(bg, fg, a, 15);
    }
  }
}

void text(const char *s, int x, int y, bool large, color_t fg, color_t bg) {
  int cell = large ? FONT_LW : FONT_SW, h = large ? FONT_LH : FONT_SH;
  int cx = x;
  bool first = true;
  while (*s) {
    uint32_t cp = next_cp(&s);
    if (!cp) continue;
    int l = 0, w = cell;
    if (!s_mono) {
      metrics(cp, large, &l, &w);
      if (!first) {  // 1 point entre deux lettres
        fill(cx, y, 1, h, bg);
        cx++;
      }
    }
    first = false;
    if (w > 0 && cx + w > s_clip.x && cx < s_clip.x + s_clip.w) {
      if (cp == ' ' || cp == 0xA0) fill(cx, y, w, h, bg);
      else draw_glyph(cp, cx, y, large, fg, bg, l, w);
    }
    cx += w;
  }
}

void text_center(const char *s, int cx, int y, bool large, color_t fg, color_t bg) {
  text(s, cx - text_w(s, large) / 2, y, large, fg, bg);
}
void text_right(const char *s, int rx, int y, bool large, color_t fg, color_t bg) {
  text(s, rx - text_w(s, large), y, large, fg, bg);
}

void status_bar(const char *title) {
  ui_noclip();
  fill(0, 0, SCR_W, SB_H, C_ACC);
  static const char *const ANG[3] = {"rad", "deg", "gra"};
  text(ANG[(unsigned)g_settings.angle < 3 ? g_settings.angle : 0], 5, 2, false, C_WHITE, C_ACC);
  if (g_shift || g_alpha) {
    const char *m = g_alpha ? (g_shift ? "A" : "a") : "shift";
    int w = text_w(m, false) + 4;
    fill_round(32, 3, w, 12, 3, C_ACC_S);
    text(m, 34, 2, false, C_WHITE, C_ACC_S);
  }
  text_center(title, SCR_W / 2, 2, false, C_WHITE, C_ACC);
  // Batterie : contour, niveau (0 à 5) et éclair pendant la charge
  int level;
  bool charging;
  plat_battery(&level, &charging);
  int bx = SCR_W - 26, by = 4;
  fill(bx, by, 18, 10, C_WHITE);
  fill(bx + 1, by + 1, 16, 8, C_ACC);
  fill(bx + 18, by + 3, 2, 4, C_WHITE);
  int lw = level * 14 / 5;
  if (lw > 0) fill(bx + 2, by + 2, lw, 6, level <= 1 && !charging ? C_CORAL : C_WHITE);
  if (charging) {
    fill(bx + 7, by + 2, 2, 3, C_ACC);
    fill(bx + 8, by + 4, 2, 2, C_ACC);
    fill(bx + 9, by + 5, 2, 3, C_ACC);
  }
}

/* Retour à l'écran d'accueil (touche maison) ou fin du programme
 * (simulateur) depuis n'importe quel écran. */
jmp_buf g_home_jmp;

ev_t next_event(int timeout_ms) {
  ui_flush();
  for (;;) {
    int32_t t = timeout_ms;
    ev_t e = plat_event(&t);
    if (e == K_HOME) longjmp(g_home_jmp, 1);
    if (e == K_TERMINATION) longjmp(g_home_jmp, 2);
    if (e >= K_SPECIAL) {  // délai écoulé ou autre événement du système
      if (timeout_ms >= 0 && t <= 0) return EV_NONE;
      continue;
    }
    if (e == K_SHIFT) { g_shift = !g_shift; return e; }
    if (e == K_ALPHA) { g_alpha = !g_alpha; return e; }
    if (e == K_ALPHA_LOCK) { g_alpha = 2; g_shift = 0; return e; }
    g_shift = 0;
    if (g_alpha == 1) g_alpha = 0;
    return e;
  }
}

void toast(const char *msg) {
  int w = text_w(msg, false) + 16;
  int x = (SCR_W - w) / 2, y = SCR_H - 30;
  fill_round(x, y, w, 22, 6, C_INK);
  text(msg, x + 8, y + 4, false, C_WHITE, C_INK);
}

/* Message important : cadre noir, texte blanc, boutons côte à côte ;
 * le bouton choisi est jaune et suit les flèches. Lignes séparées par \n. */
int alert(const char *msg, const char *const *btns, int n, int sel) {
  const char *ln[6];
  int nl = 0, lens[6];
  for (const char *p = msg; *p && nl < 6;) {
    const char *q = strchr(p, '\n');
    int k = q ? (int)(q - p) : (int)strlen(p);
    ln[nl] = p;
    lens[nl++] = k;
    p += k + (q ? 1 : 0);
  }
  int w = SCR_W - 40, x = 20, bh = 26;
  int h = 16 + nl * (FONT_LH + 2) + 12 + bh + 12;
  int y = SB_H + (SCR_H - SB_H - h) / 2;
  for (;;) {
    fill_round(x, y, w, h, 8, C_INK);
    char b[64];
    for (int i = 0; i < nl; i++) {
      int k = lens[i] < 63 ? lens[i] : 63;
      memcpy(b, ln[i], k);
      b[k] = 0;
      text_center(b, SCR_W / 2, y + 16 + i * (FONT_LH + 2), true, C_WHITE, C_INK);
    }
    int by = y + h - 12 - bh, gap = 10, bw = (w - 24 - gap * (n - 1)) / n;
    for (int i = 0; i < n; i++) {
      int bx = x + 12 + i * (bw + gap);
      bool on = i == sel;
      color_t bg = on ? C_ACC : C_DARKG;
      fill_round(bx, by, bw, bh, 5, bg);
      text_center(btns[i], bx + bw / 2, by + (bh - FONT_SH) / 2, false, on ? C_INK : C_WHITE, bg);
    }
    ev_t e = next_event(-1);
    if ((e == K_LEFT || e == K_UP) && sel > 0) sel--;
    else if ((e == K_RIGHT || e == K_DOWN) && sel < n - 1) sel++;
    else if (e == K_OK || e == K_EXE) return sel;
    else if (e == K_BACK) return -1;
  }
}

typedef struct {
  const char *title;
  const char *const *items;
  int n, sel, top, rows, x, y, w, h;
  bool sub;
} menu_t;

#define MENU_RH 28
#define MENU_TH 22

/* Petite flèche jaune (rubrique avec suite). */
void chevron_draw(int x, int cy) {
  for (int k = 0; k < 5; k++) fill(x + k, cy - 4 + k, 1, 9 - 2 * k, C_ACC);
}

static void menu_draw(void *ctx) {
  const menu_t *m = ctx;
  fill(m->x, m->y, m->w, MENU_TH, C_BG2);
  text(m->title, m->x + 10, m->y + (MENU_TH - FONT_SH) / 2, false, C_GRAYT, C_BG2);
  fill(m->x, m->y + MENU_TH - 1, m->w, 1, C_LINE);
  for (int r = 0; r < m->rows; r++) {
    int i = m->top + r, ry = m->y + MENU_TH + r * MENU_RH;
    color_t bg = i == m->sel ? C_SEL : C_WHITE;
    fill(m->x, ry, m->w, MENU_RH - 1, bg);
    fill(m->x, ry + MENU_RH - 1, m->w, 1, C_LINE);
    ui_clip(m->x, ry, m->w - (m->sub ? 22 : 6), MENU_RH);
    // « modèle   description » : modèle en grand, description en petit gris
    const char *it = m->items[i], *sp = strstr(it, "  ");
    if (sp) {
      char b[48];
      int k = (int)(sp - it) < 47 ? (int)(sp - it) : 47;
      memcpy(b, it, k);
      b[k] = 0;
      while (*sp == ' ') sp++;
      text(b, m->x + 10, ry + (MENU_RH - 1 - FONT_LH) / 2, true, C_INK, bg);
      text_right(sp, m->x + m->w - (m->sub ? 24 : 10), ry + (MENU_RH - 1 - FONT_SH) / 2, false, C_GRAYT, bg);
    } else {
      text(it, m->x + 10, ry + (MENU_RH - 1 - FONT_LH) / 2, true, C_INK, bg);
    }
    ui_clip(m->x, m->y, m->w, m->h);
    if (m->sub) chevron_draw(m->x + m->w - 14, ry + MENU_RH / 2);
  }
  ui_noclip();
  // barre de défilement
  if (m->n > m->rows) {
    int h = m->rows * MENU_RH, bh = h * m->rows / m->n;
    if (bh < 8) bh = 8;
    int by = m->y + MENU_TH + (h - bh) * m->top / (m->n - m->rows);
    fill(m->x + m->w - 3, by, 2, bh, C_ACC);
  }
}

bool g_menu_sub;

int menu(const char *title, const char *const *items, int n, int sel) {
  bool sub = g_menu_sub;
  g_menu_sub = false;
  int maxrows = (SCR_H - SB_H - 12 - MENU_TH) / MENU_RH;
  menu_t m = {title, items, n, sel < 0 ? 0 : sel, 0, n < maxrows ? n : maxrows, 8, SB_H + 6, SCR_W - 16, 0, sub};
  m.h = MENU_TH + m.rows * MENU_RH;
  fill(m.x - 1, m.y - 1, m.w + 2, m.h + 2, C_GRAYB);
  for (;;) {
    if (m.sel < m.top) m.top = m.sel;
    if (m.sel >= m.top + m.rows) m.top = m.sel - m.rows + 1;
    ui_area(m.x, m.y, m.w, m.h, menu_draw, &m);
    ev_t e = next_event(-1);
    if (e == K_UP) m.sel = m.sel > 0 ? m.sel - 1 : n - 1;
    else if (e == K_DOWN) m.sel = m.sel < n - 1 ? m.sel + 1 : 0;
    else if (e == K_OK || e == K_EXE || e == K_RIGHT) return m.sel;
    else if (e == K_BACK || e == K_LEFT || e == K_TOOLBOX) return -1;
  }
}

void tabs(const char *const *names, int n, int sel, bool focused) {
  int y = SB_H, h = 20, w = SCR_W / n;
  fill(0, y, SCR_W, h, C_WHITE);
  for (int i = 0; i < n; i++) {
    int x = i * w;
    bool on = i == sel;
    color_t bg = on && focused ? C_ACC : C_WHITE;
    if (on && focused) fill(x, y, w, h - 1, bg);
    text_center(names[i], x + w / 2, y + 3, false, on ? (focused ? C_INK : C_ACC_D) : C_MUTED, bg);
    if (on && !focused) fill(x + w / 4, y + h - 3, w / 2, 2, C_ACC);
  }
  fill(0, y + h - 1, SCR_W, 1, C_LINE);
}
