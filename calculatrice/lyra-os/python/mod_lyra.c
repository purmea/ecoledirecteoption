// Lyra : modules Python propres à la calculatrice (kandinsky, ion, time).
// Les noms des fonctions suivent ceux qu'utilisent les programmes écrits pour
// calculatrice ; le code est celui de Lyra.
#include <string.h>

#include "py/mphal.h"
#include "py/obj.h"
#include "py/objtuple.h"
#include "py/runtime.h"

#include "../src/plat.h"
#include "../src/ui.h"
#include "lyra_py.h"

/* ---------- kandinsky : dessin sur l'écran (320 × 222 sous la barre) ---------- */

typedef struct {
  const char *name;
  uint8_t r, g, b;
} named_color_t;

static const named_color_t NAMED[] = {
    {"black", 0, 0, 0},         {"white", 255, 255, 255}, {"red", 255, 0, 0},
    {"green", 0, 200, 0},       {"blue", 0, 0, 255},      {"yellow", 255, 255, 0},
    {"orange", 255, 165, 0},    {"pink", 255, 170, 180},  {"purple", 128, 0, 160},
    {"brown", 140, 80, 20},     {"gray", 128, 128, 128},  {"grey", 128, 128, 128},
    {"cyan", 0, 255, 255},      {"magenta", 255, 0, 255},
};

static int hexval(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static int channel(mp_obj_t o) {
  mp_int_t v = mp_obj_is_float(o) ? (mp_int_t)mp_obj_get_float(o) : mp_obj_get_int(o);
  return v < 0 ? 0 : v > 255 ? 255 : (int)v;
}

static color_t to_color(mp_obj_t o) {
  if (mp_obj_is_str(o)) {
    const char *s = mp_obj_str_get_str(o);
    if (s[0] == '#' && strlen(s) == 7) {
      int v[6];
      for (int i = 0; i < 6; i++)
        if ((v[i] = hexval(s[i + 1])) < 0) goto bad;
      return RGB(v[0] * 16 + v[1], v[2] * 16 + v[3], v[4] * 16 + v[5]);
    }
    for (size_t i = 0; i < sizeof NAMED / sizeof NAMED[0]; i++)
      if (!strcmp(s, NAMED[i].name)) return RGB(NAMED[i].r, NAMED[i].g, NAMED[i].b);
    goto bad;
  }
  if (mp_obj_is_int(o)) return (color_t)mp_obj_get_int(o);
  if (mp_obj_is_type(o, &mp_type_tuple) || mp_obj_is_type(o, &mp_type_list)) {
    size_t n;
    mp_obj_t *items;
    mp_obj_get_array(o, &n, &items);
    if (n == 3) return RGB(channel(items[0]), channel(items[1]), channel(items[2]));
  }
bad:
  mp_raise_ValueError(MP_ERROR_TEXT("couleur incorrecte"));
}

static mp_obj_t from_color(color_t c) {
  // 5 ou 6 bits par composante, étendus à 8 bits (blanc → 255, 255, 255)
  int r = c >> 11, g = (c >> 5) & 63, b = c & 31;
  mp_obj_t t[3] = {
      MP_OBJ_NEW_SMALL_INT((r << 3) | (r >> 2)),
      MP_OBJ_NEW_SMALL_INT((g << 2) | (g >> 4)),
      MP_OBJ_NEW_SMALL_INT((b << 3) | (b >> 2)),
  };
  return mp_obj_new_tuple(3, t);
}

static void canvas(void) {
  py_app_canvas();
  ui_clip(0, SB_H, SCR_W, SCR_H - SB_H);
}

static mp_obj_t k_color(size_t n, const mp_obj_t *args) {
  if (n == 1) return from_color(to_color(args[0]));
  return from_color(RGB(channel(args[0]), channel(args[1]), channel(args[2])));
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(k_color_obj, 1, 3, k_color);

static mp_obj_t k_set_pixel(mp_obj_t x, mp_obj_t y, mp_obj_t c) {
  color_t col = to_color(c);
  canvas();
  fill(mp_obj_get_int(x), mp_obj_get_int(y) + SB_H, 1, 1, col);
  ui_noclip();
  return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_3(k_set_pixel_obj, k_set_pixel);

static mp_obj_t k_get_pixel(mp_obj_t x, mp_obj_t y) {
  mp_int_t px = mp_obj_get_int(x), py = mp_obj_get_int(y) + SB_H;
  if (px < 0 || px >= SCR_W || py < SB_H || py >= SCR_H) return from_color(0);
  uint16_t c = 0;
  plat_pull((int)px, (int)py, 1, 1, &c);
  return from_color(c);
}
static MP_DEFINE_CONST_FUN_OBJ_2(k_get_pixel_obj, k_get_pixel);

static mp_obj_t k_fill_rect(size_t n, const mp_obj_t *args) {
  (void)n;
  color_t col = to_color(args[4]);
  mp_int_t x = mp_obj_get_int(args[0]), y = mp_obj_get_int(args[1]);
  mp_int_t w = mp_obj_get_int(args[2]), h = mp_obj_get_int(args[3]);
  if (w < 0) { x += w; w = -w; }
  if (h < 0) { y += h; h = -h; }
  canvas();
  fill(x, y + SB_H, w, h, col);
  ui_noclip();
  return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(k_fill_rect_obj, 5, 5, k_fill_rect);

static mp_obj_t k_draw_string(size_t n, const mp_obj_t *args) {
  const char *s = mp_obj_str_get_str(args[0]);
  color_t fg = n > 3 ? to_color(args[3]) : RGB(0, 0, 0);
  color_t bg = n > 4 ? to_color(args[4]) : RGB(255, 255, 255);
  bool small = n > 5 && mp_obj_is_true(args[5]);
  mp_int_t x = mp_obj_get_int(args[1]), y = mp_obj_get_int(args[2]) + SB_H;
  canvas();
  // une ligne par « \n »
  char line[128];
  while (*s) {
    size_t k = 0;
    while (s[k] && s[k] != '\n' && k < sizeof line - 1) k++;
    memcpy(line, s, k);
    line[k] = 0;
    text(line, x, y, !small, fg, bg);
    y += small ? FONT_SH : FONT_LH;
    s += k;
    if (*s == '\n') s++;
  }
  ui_noclip();
  return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(k_draw_string_obj, 3, 6, k_draw_string);

// Segment épais (utilisé par turtle et matplotlib)
static mp_obj_t k_line(size_t n, const mp_obj_t *args) {
  mp_int_t x0 = mp_obj_get_int(args[0]), y0 = mp_obj_get_int(args[1]);
  mp_int_t x1 = mp_obj_get_int(args[2]), y1 = mp_obj_get_int(args[3]);
  color_t col = to_color(args[4]);
  mp_int_t w = n > 5 ? mp_obj_get_int(args[5]) : 1;
  if (w < 1) w = 1;
  if (w > 20) w = 20;
  canvas();
  mp_int_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
  mp_int_t dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
  mp_int_t err = dx + dy, o = (w - 1) / 2;
  for (int guard = 0; guard < 4000; guard++) {
    fill(x0 - o, y0 - o + SB_H, w, w, col);
    if (x0 == x1 && y0 == y1) break;
    mp_int_t e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
  ui_noclip();
  return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(k_line_obj, 5, 6, k_line);

// Copie d'un rectangle de l'écran (pour effacer la tortue sans toucher au dessin)
static mp_obj_t k_grab(size_t n, const mp_obj_t *args) {
  (void)n;
  mp_int_t x = mp_obj_get_int(args[0]), y = mp_obj_get_int(args[1]) + SB_H;
  mp_int_t w = mp_obj_get_int(args[2]), h = mp_obj_get_int(args[3]);
  if (x < 0 || w <= 0 || h <= 0 || x + w > SCR_W || y < SB_H || y + h > SCR_H || w * h > 1024) return mp_const_none;
  canvas();
  ui_noclip();
  uint16_t px[1024];
  plat_pull((int)x, (int)y, (int)w, (int)h, px);
  return mp_obj_new_bytes((const byte *)px, (size_t)(w * h * 2));
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(k_grab_obj, 4, 4, k_grab);

static mp_obj_t k_put(size_t n, const mp_obj_t *args) {
  (void)n;
  if (args[4] == mp_const_none) return mp_const_none;
  mp_int_t x = mp_obj_get_int(args[0]), y = mp_obj_get_int(args[1]) + SB_H;
  mp_int_t w = mp_obj_get_int(args[2]), h = mp_obj_get_int(args[3]);
  mp_buffer_info_t bi;
  mp_get_buffer_raise(args[4], &bi, MP_BUFFER_READ);
  if (w <= 0 || h <= 0 || bi.len != (size_t)(w * h * 2) || x < 0 || x + w > SCR_W || y < SB_H || y + h > SCR_H)
    return mp_const_none;
  uint16_t px[1024];
  memcpy(px, bi.buf, bi.len);
  plat_push((int)x, (int)y, (int)w, (int)h, px);
  return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_VAR_BETWEEN(k_put_obj, 5, 5, k_put);

static const mp_rom_map_elem_t kandinsky_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_kandinsky)},
    {MP_ROM_QSTR(MP_QSTR_color), MP_ROM_PTR(&k_color_obj)},
    {MP_ROM_QSTR(MP_QSTR_set_pixel), MP_ROM_PTR(&k_set_pixel_obj)},
    {MP_ROM_QSTR(MP_QSTR_get_pixel), MP_ROM_PTR(&k_get_pixel_obj)},
    {MP_ROM_QSTR(MP_QSTR_fill_rect), MP_ROM_PTR(&k_fill_rect_obj)},
    {MP_ROM_QSTR(MP_QSTR_draw_string), MP_ROM_PTR(&k_draw_string_obj)},
    {MP_ROM_QSTR(MP_QSTR__line), MP_ROM_PTR(&k_line_obj)},
    {MP_ROM_QSTR(MP_QSTR__grab), MP_ROM_PTR(&k_grab_obj)},
    {MP_ROM_QSTR(MP_QSTR__put), MP_ROM_PTR(&k_put_obj)},
};
static MP_DEFINE_CONST_DICT(kandinsky_globals, kandinsky_table);
const mp_obj_module_t lyra_kandinsky_module = {
    .base = {&mp_type_module},
    .globals = (mp_obj_dict_t *)&kandinsky_globals,
};
MP_REGISTER_MODULE(MP_QSTR_kandinsky, lyra_kandinsky_module);

/* ---------- ion : état des touches ---------- */

static mp_obj_t ion_keydown(mp_obj_t k) { return mp_obj_new_bool(plat_key_down((int)mp_obj_get_int(k))); }
static MP_DEFINE_CONST_FUN_OBJ_1(ion_keydown_obj, ion_keydown);

#define KEY(name, v) {MP_ROM_QSTR(MP_QSTR_KEY_##name), MP_ROM_INT(v)}
static const mp_rom_map_elem_t ion_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_ion)},
    {MP_ROM_QSTR(MP_QSTR_keydown), MP_ROM_PTR(&ion_keydown_obj)},
    KEY(LEFT, 0), KEY(UP, 1), KEY(DOWN, 2), KEY(RIGHT, 3), KEY(OK, 4), KEY(BACK, 5),
    KEY(HOME, 6), KEY(ONOFF, 8), KEY(SHIFT, 12), KEY(ALPHA, 13), KEY(XNT, 14), KEY(VAR, 15),
    KEY(TOOLBOX, 16), KEY(BACKSPACE, 17), KEY(EXP, 18), KEY(LN, 19), KEY(LOG, 20),
    KEY(IMAGINARY, 21), KEY(COMMA, 22), KEY(POWER, 23), KEY(SINE, 24), KEY(COSINE, 25),
    KEY(TANGENT, 26), KEY(PI, 27), KEY(SQRT, 28), KEY(SQUARE, 29), KEY(SEVEN, 30),
    KEY(EIGHT, 31), KEY(NINE, 32), KEY(LEFTPARENTHESIS, 33), KEY(RIGHTPARENTHESIS, 34),
    KEY(FOUR, 36), KEY(FIVE, 37), KEY(SIX, 38), KEY(MULTIPLICATION, 39), KEY(DIVISION, 40),
    KEY(ONE, 42), KEY(TWO, 43), KEY(THREE, 44), KEY(PLUS, 45), KEY(MINUS, 46), KEY(ZERO, 48),
    KEY(DOT, 49), KEY(EE, 50), KEY(ANS, 51), KEY(EXE, 52),
};
static MP_DEFINE_CONST_DICT(ion_globals, ion_table);
const mp_obj_module_t lyra_ion_module = {
    .base = {&mp_type_module},
    .globals = (mp_obj_dict_t *)&ion_globals,
};
MP_REGISTER_MODULE(MP_QSTR_ion, lyra_ion_module);

/* ---------- time : attente et horloge ---------- */

static mp_obj_t time_sleep(mp_obj_t s) {
  mp_float_t d = mp_obj_get_float(s);
  if (d <= 0) return mp_const_none;
  uint32_t start = plat_millis(), ms = (uint32_t)(d * 1000);
  for (;;) {
    uint32_t done = plat_millis() - start;
    if (done >= ms) break;
    plat_msleep(ms - done > 10 ? 10 : ms - done);
    lyra_py_poll();
    mp_handle_pending(true);
  }
  return mp_const_none;
}
static MP_DEFINE_CONST_FUN_OBJ_1(time_sleep_obj, time_sleep);

static mp_obj_t time_monotonic(void) { return mp_obj_new_float(plat_millis() / 1000.0); }
static MP_DEFINE_CONST_FUN_OBJ_0(time_monotonic_obj, time_monotonic);

static const mp_rom_map_elem_t time_table[] = {
    {MP_ROM_QSTR(MP_QSTR___name__), MP_ROM_QSTR(MP_QSTR_time)},
    {MP_ROM_QSTR(MP_QSTR_sleep), MP_ROM_PTR(&time_sleep_obj)},
    {MP_ROM_QSTR(MP_QSTR_monotonic), MP_ROM_PTR(&time_monotonic_obj)},
};
static MP_DEFINE_CONST_DICT(time_globals, time_table);
const mp_obj_module_t lyra_time_module = {
    .base = {&mp_type_module},
    .globals = (mp_obj_dict_t *)&time_globals,
};
MP_REGISTER_MODULE(MP_QSTR_time, lyra_time_module);
