#include "editor.h"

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
  eadk_event_t ev;
  const char *s;
} keymap_t;

static const keymap_t KEYS[] = {
    {eadk_event_zero, "0"}, {eadk_event_one, "1"}, {eadk_event_two, "2"}, {eadk_event_three, "3"},
    {eadk_event_four, "4"}, {eadk_event_five, "5"}, {eadk_event_six, "6"}, {eadk_event_seven, "7"},
    {eadk_event_eight, "8"}, {eadk_event_nine, "9"}, {eadk_event_dot, "."},
    {eadk_event_plus, "+"}, {eadk_event_minus, "-"}, {eadk_event_multiplication, "\xc3\x97"},
    {eadk_event_division, "/"}, {eadk_event_left_parenthesis, "("}, {eadk_event_right_parenthesis, ")"},
    {eadk_event_power, "^"}, {eadk_event_square, "^2"}, {eadk_event_sqrt, "\xe2\x88\x9a("},
    {eadk_event_pi, "\xcf\x80"}, {eadk_event_exp, "e^("}, {eadk_event_ln, "ln("}, {eadk_event_log, "log("},
    {eadk_event_sine, "sin("}, {eadk_event_cosine, "cos("}, {eadk_event_tangent, "tan("},
    {eadk_event_arcsine, "asin("}, {eadk_event_arccosine, "acos("}, {eadk_event_arctangent, "atan("},
    {eadk_event_ee, "\xe1\xb4\x87"}, {eadk_event_ans, "ans"}, {eadk_event_comma, ","},
    {eadk_event_xnt, "x"}, {eadk_event_exclamation, "!"}, {eadk_event_space, " "},
    {eadk_event_lower_a, "a"}, {eadk_event_lower_b, "b"}, {eadk_event_lower_c, "c"}, {eadk_event_lower_d, "d"},
    {eadk_event_lower_e, "e"}, {eadk_event_lower_f, "f"}, {eadk_event_lower_g, "g"}, {eadk_event_lower_h, "h"},
    {eadk_event_lower_i, "i"}, {eadk_event_lower_j, "j"}, {eadk_event_lower_k, "k"}, {eadk_event_lower_l, "l"},
    {eadk_event_lower_m, "m"}, {eadk_event_lower_n, "n"}, {eadk_event_lower_o, "o"}, {eadk_event_lower_p, "p"},
    {eadk_event_lower_q, "q"}, {eadk_event_lower_r, "r"}, {eadk_event_lower_s, "s"}, {eadk_event_lower_t, "t"},
    {eadk_event_lower_u, "u"}, {eadk_event_lower_v, "v"}, {eadk_event_lower_w, "w"}, {eadk_event_lower_x, "x"},
    {eadk_event_lower_y, "y"}, {eadk_event_lower_z, "z"},
};

bool ed_key(editor_t *e, eadk_event_t ev) {
  for (size_t i = 0; i < sizeof(KEYS) / sizeof(KEYS[0]); i++) {
    if (KEYS[i].ev == ev) {
      ed_insert(e, KEYS[i].s);
      return true;
    }
  }
  switch (ev) {
    case eadk_event_backspace: backspace(e); return true;
    case eadk_event_clear: ed_clear(e); return true;
    case eadk_event_left: e->cur = prev_pos(e, e->cur); return true;
    case eadk_event_right: e->cur = next_pos(e, e->cur); return true;
    case eadk_event_shift_left: e->cur = 0; return true;
    case eadk_event_shift_right: e->cur = e->len; return true;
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
    eadk_event_t ev = next_event(500);
    if (ev == EV_NONE) { on = !on; continue; }
    on = true;
    if (ev == eadk_event_exe || ev == eadk_event_ok) {
      strncpy(out, ed.buf, max - 1);
      out[max - 1] = 0;
      return true;
    }
    if (ev == eadk_event_back) return false;
    ed_key(&ed, ev);
  }
}
