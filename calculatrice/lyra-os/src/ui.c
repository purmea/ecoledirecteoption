#include "compat.h"
#include "ui.h"

#include <setjmp.h>
#include <string.h>

#include "lyra.h"
#include "plat.h"
#include "res.h"

int g_shift = 0, g_alpha = 0;

/* Image de l'écran. Sur la calculatrice, elle occupe la zone de mémoire de
 * travail prévue par le système (section .bss.$poincare_pool). */
#ifdef PLATFORM_DEVICE
__attribute__((section(".bss.$poincare_pool"), used))
#endif
color_t g_fb[SCR_H][SCR_W];

// Zone modifiée depuis le dernier envoi (lignes d_y0 à d_y1 exclue)
static int d_y0 = SCR_H, d_y1 = 0;
static inline void dirty(int y0, int y1) {
  if (y0 < d_y0) d_y0 = y0;
  if (y1 > d_y1) d_y1 = y1;
}

void ui_flush(void) {
  if (d_y1 <= d_y0) return;
  plat_vblank();
  plat_push(0, d_y0, SCR_W, d_y1 - d_y0, &g_fb[d_y0][0]);
  d_y0 = SCR_H;
  d_y1 = 0;
}

void ui_refresh_screen(void) {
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

void fill(int x, int y, int w, int h, color_t c) {
  int x1 = x + w, y1 = y + h;
  if (x < s_clip.x) x = s_clip.x;
  if (y < s_clip.y) y = s_clip.y;
  if (x1 > s_clip.x + s_clip.w) x1 = s_clip.x + s_clip.w;
  if (y1 > s_clip.y + s_clip.h) y1 = s_clip.y + s_clip.h;
  if (x1 <= x || y1 <= y) return;
  dirty(y, y1);
  for (int j = y; j < y1; j++) {
    color_t *row = &g_fb[j][x];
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
  for (int j = 0; j < h; j++) {
    int yy = y + j;
    if (yy < s_clip.y || yy >= s_clip.y + s_clip.h) continue;
    for (int i = 0; i < w; i++) {
      int xx = x + i;
      if (xx < s_clip.x || xx >= s_clip.x + s_clip.w) continue;
      int a = alpha ? alpha[j * w + i] : 255;
      if (a == 0) continue;
      g_fb[yy][xx] = a == 255 ? px[j * w + i] : mix(g_fb[yy][xx], px[j * w + i], a, 255);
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

int text_w(const char *s, bool large) { return text_len(s) * (large ? FONT_LW : FONT_SW); }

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

static const uint8_t *glyph(uint32_t cp, bool large) {
  int lo = 0, hi = FONT_COUNT - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    if (FONT_CODES[mid] == cp) {
      int bytes = large ? (FONT_LW * FONT_LH + 1) / 2 : (FONT_SW * FONT_SH + 1) / 2;
      return (large ? FONT_L : FONT_S) + mid * bytes;
    }
    if (FONT_CODES[mid] < cp) lo = mid + 1;
    else hi = mid - 1;
  }
  return 0;
}

static void draw_glyph(uint32_t cp, int x, int y, bool large, color_t fg, color_t bg) {
  int w = large ? FONT_LW : FONT_SW, h = large ? FONT_LH : FONT_SH;
  fill(x, y, w, h, bg);
  const uint8_t *g = glyph(cp, large);
  if (!g) g = glyph('?', large);
  for (int j = 0; j < h; j++) {
    int yy = y + j;
    if (yy < s_clip.y || yy >= s_clip.y + s_clip.h) continue;
    for (int i = 0; i < w; i++) {
      int k = j * w + i;
      int a = (k & 1) ? (g[k >> 1] & 15) : (g[k >> 1] >> 4);
      if (!a) continue;
      int xx = x + i;
      if (xx < s_clip.x || xx >= s_clip.x + s_clip.w) continue;
      g_fb[yy][xx] = a == 15 ? fg : mix(bg, fg, a, 15);
    }
  }
}

void text(const char *s, int x, int y, bool large, color_t fg, color_t bg) {
  int cw = large ? FONT_LW : FONT_SW;
  int cx = x;
  while (*s) {
    uint32_t cp, nx = 0;
    s += utf8(s, &cp);
    if (cp >= 0x300 && cp <= 0x36F) continue;  // marque isolée
    if (*s) {
      int k = utf8(s, &nx);
      if (nx >= 0x300 && nx <= 0x36F) {
        uint32_t c2 = compose(cp, nx);
        if (c2) cp = c2;
        s += k;
      }
    }
    if (cx + cw > s_clip.x && cx < s_clip.x + s_clip.w) draw_glyph(cp, cx, y, large, fg, bg);
    cx += cw;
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
  text(g_settings.deg ? "deg" : "rad", 5, 2, false, C_INK, C_ACC);
  if (g_shift || g_alpha) {
    const char *m = g_alpha ? (g_shift ? "A" : "a") : "shift";
    int w = text_w(m, false) + 4;
    fill_round(32, 3, w, 12, 3, C_ACC_S);
    text(m, 34, 2, false, C_WHITE, C_ACC_S);
  }
  // Titre en petites capitales espacées
  char sp[96];
  int n = 0;
  for (const char *p = title; *p && n < 90;) {
    uint32_t cp;
    int k = utf8(p, &cp);
    memcpy(sp + n, p, k);
    n += k;
    p += k;
    uint32_t nx = 0;
    if (*p) utf8(p, &nx);
    if (*p && !(nx >= 0x300 && nx <= 0x36F)) sp[n++] = ' ';
  }
  sp[n] = 0;
  text_center(sp, SCR_W / 2, 2, false, C_INK, C_ACC);
  // Batterie : contour, niveau (0 à 5) et éclair pendant la charge
  int level;
  bool charging;
  plat_battery(&level, &charging);
  int bx = SCR_W - 26, by = 4;
  fill(bx, by, 18, 10, C_INK);
  fill(bx + 1, by + 1, 16, 8, C_ACC);
  fill(bx + 18, by + 3, 2, 4, C_INK);
  int lw = level * 14 / 5;
  if (lw > 0) fill(bx + 2, by + 2, lw, 6, level <= 1 && !charging ? C_CORAL : C_INK);
  if (charging) {
    fill(bx + 7, by + 2, 2, 3, C_WHITE);
    fill(bx + 8, by + 4, 2, 2, C_WHITE);
    fill(bx + 9, by + 5, 2, 3, C_WHITE);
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

int menu(const char *title, const char *const *items, int n, int sel) {
  const int rowh = 22, maxrows = 8;
  int rows = n < maxrows ? n : maxrows;
  int w = 220;
  for (int i = 0; i < n; i++) {
    int iw = text_w(items[i], false) + 24;
    if (iw > w) w = iw;
  }
  if (w > SCR_W - 16) w = SCR_W - 16;
  int h = 22 + rows * rowh + 4;
  int x = (SCR_W - w) / 2, y = SB_H + (SCR_H - SB_H - h) / 2;
  int top = 0;
  bool frame = true;
  for (;;) {
    if (sel < top) top = sel;
    if (sel >= top + rows) top = sel - rows + 1;
    if (frame) {
      fill_round(x - 1, y - 1, w + 2, h + 2, 7, C_AXIS);
      frame = false;
    }
    fill_round(x, y, w, h, 6, C_WHITE);
    text(title, x + 10, y + 4, false, C_ACC_D, C_WHITE);
    fill(x, y + 21, w, 1, C_LINE);
    for (int r = 0; r < rows; r++) {
      int i = top + r, ry = y + 22 + r * rowh;
      color_t bg = i == sel ? C_ACC_L : C_WHITE;
      fill(x + 2, ry, w - 4, rowh, bg);
      if (i == sel) fill(x + 2, ry, 3, rowh, C_ACC);
      text(items[i], x + 12, ry + 4, false, C_INK, bg);
    }
    if (top > 0) text_right("^", x + w - 6, y + 4, false, C_MUTED, C_WHITE);
    if (top + rows < n) text_right("v", x + w - 6, y + h - 16, false, C_MUTED, C_WHITE);
    ev_t e = next_event(-1);
    if (e == K_UP) sel = sel > 0 ? sel - 1 : n - 1;
    else if (e == K_DOWN) sel = sel < n - 1 ? sel + 1 : 0;
    else if (e == K_OK || e == K_EXE || e == K_RIGHT) return sel;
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
