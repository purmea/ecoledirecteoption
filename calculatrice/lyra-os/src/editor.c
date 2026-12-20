#include "compat.h"
#include "editor.h"
#include "expr.h"

#include <string.h>

void ed_clear(editor_t *e) {
  e->buf[0] = 0;
  e->len = e->cur = e->first = 0;
}

void ed_set(editor_t *e, const char *s) {
  ed_clear(e);
  ed_insert(e, s);
}

void ed_insert(editor_t *e, const char *s) {
  int n = (int)strlen(s);
  if (e->len + n > ED_MAX) return;
  memmove(e->buf + e->cur + n, e->buf + e->cur, e->len - e->cur + 1);
  memcpy(e->buf + e->cur, s, n);
  e->len += n;
  e->cur += n;
}

static bool cont(char c) { return ((unsigned char)c & 0xC0) == 0x80; }

static int prev_pos(editor_t *e, int p) {
  if (p <= 0) return 0;
  p--;
  while (p > 0 && cont(e->buf[p])) p--;
  return p;
}
static int next_pos(editor_t *e, int p) {
  if (p >= e->len) return e->len;
  p++;
  while (p < e->len && cont(e->buf[p])) p++;
  return p;
}

static void backspace(editor_t *e) {
  if (e->cur == 0) return;
  int start = prev_pos(e, e->cur);
  // « sin( », « √( », « e^( » s'effacent d'un coup
  if (e->buf[start] == '(') {
    int s = start;
    while (s > 0 && ((e->buf[s - 1] >= 'a' && e->buf[s - 1] <= 'z'))) s--;
    if (s < start) start = s;
    else if (start >= 3 && strncmp(e->buf + start - 3, "\xe2\x88\x9a", 3) == 0) start -= 3;
    else if (start >= 2 && strncmp(e->buf + start - 2, "e^", 2) == 0) start -= 2;
  }
  memmove(e->buf + start, e->buf + e->cur, e->len - e->cur + 1);
  e->len -= e->cur - start;
  e->cur = start;
}

typedef struct {
  ev_t ev;
  const char *s;
} keymap_t;

static const keymap_t KEYS[] = {
    {K_ZERO, "0"}, {K_ONE, "1"}, {K_TWO, "2"}, {K_THREE, "3"},
    {K_FOUR, "4"}, {K_FIVE, "5"}, {K_SIX, "6"}, {K_SEVEN, "7"},
    {K_EIGHT, "8"}, {K_NINE, "9"}, {K_DOT, "."},
    {K_PLUS, "+"}, {K_MINUS, "-"}, {K_MULTIPLICATION, "\xc3\x97"},
    {K_DIVISION, "/"}, {K_LEFT_PARENTHESIS, "("}, {K_RIGHT_PARENTHESIS, ")"},
    {K_POWER, "^"}, {K_SQUARE, "^2"}, {K_SQRT, "\xe2\x88\x9a("},
    {K_PI, "\xcf\x80"}, {K_EXP, "e^("}, {K_LN, "ln("}, {K_LOG, "log("},
    {K_SINE, "sin("}, {K_COSINE, "cos("}, {K_TANGENT, "tan("},
    {K_ARCSINE, "asin("}, {K_ARCCOSINE, "acos("}, {K_ARCTANGENT, "atan("},
    {K_EE, "\xe1\xb4\x87"}, {K_ANS, "ans"}, {K_COMMA, ","}, {K_IMAGINARY, "i"},
    {K_XNT, "x"}, {K_EXCLAMATION, "!"}, {K_SPACE, " "}, {K_EQUAL, "="},
    {K_LOWER_A, "a"}, {K_LOWER_B, "b"}, {K_LOWER_C, "c"}, {K_LOWER_D, "d"},
    {K_LOWER_E, "e"}, {K_LOWER_F, "f"}, {K_LOWER_G, "g"}, {K_LOWER_H, "h"},
    {K_LOWER_I, "i"}, {K_LOWER_J, "j"}, {K_LOWER_K, "k"}, {K_LOWER_L, "l"},
    {K_LOWER_M, "m"}, {K_LOWER_N, "n"}, {K_LOWER_O, "o"}, {K_LOWER_P, "p"},
    {K_LOWER_Q, "q"}, {K_LOWER_R, "r"}, {K_LOWER_S, "s"}, {K_LOWER_T, "t"},
    {K_LOWER_U, "u"}, {K_LOWER_V, "v"}, {K_LOWER_W, "w"}, {K_LOWER_X, "x"},
    {K_LOWER_Y, "y"}, {K_LOWER_Z, "z"},
    {K_LEFT_BRACKET, "["}, {K_RIGHT_BRACKET, "]"}, {K_LEFT_BRACE, "{"}, {K_RIGHT_BRACE, "}"},
    {K_UNDERSCORE, "_"}, {K_STO, "\xe2\x86\x92"},
};

bool ed_key(editor_t *e, ev_t ev) {
  if (ev == K_XNT && g_expr_seq) {  // dans Suites, la variable est n
    ed_insert(e, "n");
    return true;
  }
  for (size_t i = 0; i < sizeof(KEYS) / sizeof(KEYS[0]); i++) {
    if (KEYS[i].ev == ev) {
      ed_insert(e, KEYS[i].s);
      return true;
    }
  }
  // majuscules (noms d'unités : _N, _Hz, _Pa…)
  static const ev_t UP[26] = {K_UPPER_A, K_UPPER_B, K_UPPER_C, K_UPPER_D, K_UPPER_E, K_UPPER_F, K_UPPER_G, K_UPPER_H, K_UPPER_I, K_UPPER_J, K_UPPER_K, K_UPPER_L, K_UPPER_M, K_UPPER_N, K_UPPER_O, K_UPPER_P, K_UPPER_Q, K_UPPER_R, K_UPPER_S, K_UPPER_T, K_UPPER_U, K_UPPER_V, K_UPPER_W, K_UPPER_X, K_UPPER_Y, K_UPPER_Z};
  for (int i = 0; i < 26; i++) {
    if (UP[i] == ev) {
      char c[2] = {(char)('A' + i), 0};
      ed_insert(e, c);
      return true;
    }
  }
  switch (ev) {
    case K_BACKSPACE: backspace(e); return true;
    case K_CLEAR: ed_clear(e); return true;
    case K_LEFT: e->cur = prev_pos(e, e->cur); return true;
    case K_RIGHT: e->cur = next_pos(e, e->cur); return true;
    case K_SHIFT_LEFT: e->cur = 0; return true;
    case K_SHIFT_RIGHT: e->cur = e->len; return true;
    default: return false;
  }
}

static int chars_before(const char *s, int bytes) {
  int n = 0;
  for (int i = 0; i < bytes; i++)
    if (!cont(s[i])) n++;
  return n;
}

void ed_draw(editor_t *e, int x, int y, int w, const char *prefix, bool caret, color_t bg) {
  bool m = text_mono(true);
  fill(x, y, w, FONT_LH + 2, bg);
  int px = 0;
  if (prefix) {
    text(prefix, x, y, true, C_MUTED, bg);
    px = text_w(prefix, true);
  }
  int cols = (w - px - 2) / FONT_LW;
  int cc = chars_before(e->buf, e->cur), total = chars_before(e->buf, e->len);
  if (cc < e->first) e->first = cc;
  if (cc > e->first + cols) e->first = cc - cols;
  if (e->first > 0 && total - e->first < cols) e->first = total > cols ? total - cols : 0;
  // Sous-chaîne visible
  int b = 0, k = 0;
  while (k < e->first && b < e->len) { b = next_pos(e, b); k++; }
  int b2 = b, k2 = 0;
  while (k2 < cols && b2 < e->len) { b2 = next_pos(e, b2); k2++; }
  char vis[ED_MAX + 1];
  memcpy(vis, e->buf + b, b2 - b);
  vis[b2 - b] = 0;
  text(vis, x + px, y, true, C_INK, bg);
  if (e->first > 0) fill(x + px, y, 2, FONT_LH, C_ACC);
  if (b2 < e->len) fill(x + w - 2, y, 2, FONT_LH, C_ACC);
  if (caret) fill(x + px + (cc - e->first) * FONT_LW - 1, y, 2, FONT_LH, C_INK);
  text_mono(m);
}

bool prompt(const char *title, const char *label, char *out, int max) {
  editor_t ed;
  ed_set(&ed, out);
  int x = 20, w = SCR_W - 40, y = 80, h = 70;
  fill_round(x - 1, y - 1, w + 2, h + 2, 7, C_AXIS);
  fill_round(x, y, w, h, 6, C_WHITE);
  text(title, x + 10, y + 5, false, C_ACC_D, C_WHITE);
  fill(x, y + 23, w, 1, C_LINE);
  text("EXE : valider   retour : annuler", x + 10, y + h - 17, false, C_MUTED, C_WHITE);
  bool on = true;
  for (;;) {
    fill(x + 8, y + 29, w - 16, 22, C_ACC_LL);
    ed_draw(&ed, x + 12, y + 31, w - 24, label, on, C_ACC_LL);
    ev_t ev = next_event(500);
    if (ev == EV_NONE) { on = !on; continue; }
    on = true;
    if (ev == K_EXE || ev == K_OK) {
      strncpy(out, ed.buf, max - 1);
      out[max - 1] = 0;
      return true;
    }
    if (ev == K_BACK) return false;
    ed_key(&ed, ev);
  }
}
