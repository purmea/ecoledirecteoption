#include "ui.h"

#include <string.h>

#include "lyra.h"

int g_shift = 0, g_alpha = 0;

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
  eadk_display_push_rect_uniform((eadk_rect_t){(uint16_t)x, (uint16_t)y, (uint16_t)(x1 - x), (uint16_t)(y1 - y)}, c);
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

void text(const char *s, int x, int y, bool large, color_t fg, color_t bg) {
  int cw = large ? FONT_LW : FONT_SW, ch = large ? FONT_LH : FONT_SH;
  if (y < s_clip.y || y + ch > s_clip.y + s_clip.h) return;
  // On saute les caractères qui sortent de la zone visible
  char buf[256];
  int n = 0, cx = x, start = -1;
  const char *p = s;
  while (*p && n < (int)sizeof(buf) - 5) {
    uint32_t cp;
    int k = utf8(p, &cp);
    bool comb = cp >= 0x300 && cp <= 0x36F;
    int cx0 = comb ? cx - cw : cx;
    bool vis = cx0 >= s_clip.x && cx0 + cw <= s_clip.x + s_clip.w;
    if (vis) {
      if (start < 0) start = cx0;
      memcpy(buf + n, p, k);
      n += k;
    } else if (start >= 0 && !comb) {
      break;
    }
    if (!comb) cx += cw;
    p += k;
  }
  buf[n] = 0;
  if (n && start >= 0) eadk_display_draw_string(buf, (eadk_point_t){(uint16_t)start, (uint16_t)y}, large, fg, bg);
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
}

eadk_event_t next_event(int timeout_ms) {
  for (;;) {
    int32_t t = timeout_ms;
    eadk_event_t e = eadk_event_get(&t);
    if (e >= 216) {  // événements spéciaux (délai écoulé, etc.)
      if (t <= 0) return EV_NONE;
      continue;
    }
    if (e == eadk_event_shift) { g_shift = !g_shift; return e; }
    if (e == eadk_event_alpha) { g_alpha = !g_alpha; return e; }
    if (e == eadk_event_alpha_lock) { g_alpha = 2; g_shift = 0; return e; }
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
    eadk_event_t e = next_event(-1);
    if (e == eadk_event_up) sel = sel > 0 ? sel - 1 : n - 1;
    else if (e == eadk_event_down) sel = sel < n - 1 ? sel + 1 : 0;
    else if (e == eadk_event_ok || e == eadk_event_exe || e == eadk_event_right) return sel;
    else if (e == eadk_event_back || e == eadk_event_left || e == eadk_event_toolbox) return -1;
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
