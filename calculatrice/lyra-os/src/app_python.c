// Lyra : application Python (liste des scripts, éditeur, console d'exécution).
// L'interpréteur est MicroPython (licence MIT), voir python/.
#include "compat.h"

#include <stdio.h>
#include <string.h>

#include "../python/lyra_py.h"
#include "lyra.h"
#include "plat.h"
#include "widgets.h"
#include "work.h"

/* ---------- mémoire ----------
 * Pendant l'application, l'image de l'écran n'est pas utilisée (dessin direct) :
 * sa place reçoit le script ouvert, les lignes de la console et le tas de Python. */
#define SRC_MAX 16384  // script : 1 octet d'option puis le texte
#define CON_N 128      // lignes gardées par la console
#define CON_W 64       // octets par ligne (genre de ligne, texte, zéro final)
#define HEAP_OFF (SRC_MAX + CON_N * CON_W)
#define HEAP_SIZE (sizeof(g_fb) - HEAP_OFF)
#define SRC ((char *)g_fb)
#define CON ((char (*)[CON_W])((char *)g_fb + SRC_MAX))
#define BAND ((color_t *)g_work.c)  // une ligne de texte : 320 × 17 points

#define LINE_MAX 200
#define NHIST 8

typedef struct {
  int screen;  // 0 : liste, 1 : éditeur, 2 : console
  int lsel, ltop;
  char cur[32];  // script ouvert
  char hist[NHIST][LINE_MAX + 1];
  int nhist;
  bool init;
} py_state_t;
#define PS ((py_state_t *)g_app.c)
#define BLOCK (APP_FREE(sizeof(py_state_t)))  // bloc en cours de saisie dans la console
#define BLOCK_MAX 2048

// Couleurs de l'éditeur
#define C_KEYWORD C_INDIGO
#define C_STRING RGB(0x1e, 0x7a, 0x52)
#define C_NUMBER RGB(0xb8, 0x4a, 0x2a)
#define C_BUILTIN RGB(0x8e, 0x2f, 0x7e)
#define C_COMMENT C_MUTED

static void title(const char *t) { status_bar(t); }

/* ---------- touches → texte ---------- */

typedef struct {
  ev_t ev;
  const char *s;
} pykey_t;

static const pykey_t PYKEYS[] = {
    {K_ZERO, "0"}, {K_ONE, "1"}, {K_TWO, "2"}, {K_THREE, "3"}, {K_FOUR, "4"}, {K_FIVE, "5"},
    {K_SIX, "6"}, {K_SEVEN, "7"}, {K_EIGHT, "8"}, {K_NINE, "9"}, {K_DOT, "."}, {K_PLUS, "+"},
    {K_MINUS, "-"}, {K_MULTIPLICATION, "*"}, {K_DIVISION, "/"}, {K_LEFT_PARENTHESIS, "("},
    {K_RIGHT_PARENTHESIS, ")"}, {K_POWER, "**"}, {K_SQUARE, "**2"}, {K_SQRT, "sqrt("},
    {K_PI, "pi"}, {K_EXP, "exp("}, {K_LN, "log("}, {K_LOG, "log10("}, {K_SINE, "sin("},
    {K_COSINE, "cos("}, {K_TANGENT, "tan("}, {K_ARCSINE, "asin("}, {K_ARCCOSINE, "acos("},
    {K_ARCTANGENT, "atan("}, {K_EE, "e"}, {K_IMAGINARY, "1j"}, {K_COMMA, ","}, {K_XNT, "x"},
    {K_EXCLAMATION, "!"}, {K_SPACE, " "}, {K_EQUAL, "="}, {K_LOWER, "<"}, {K_GREATER, ">"},
    {K_COLON, ":"}, {K_SEMICOLON, ";"}, {K_DOUBLE_QUOTES, "\""}, {K_PERCENT, "%"},
    {K_LEFT_BRACKET, "["}, {K_RIGHT_BRACKET, "]"}, {K_LEFT_BRACE, "{"}, {K_RIGHT_BRACE, "}"},
    {K_UNDERSCORE, "_"}, {K_QUESTION, "?"}, {K_STO, "="},
};

static const char *key_text(ev_t e) {
  static char one[2];
  for (size_t i = 0; i < sizeof PYKEYS / sizeof PYKEYS[0]; i++)
    if (PYKEYS[i].ev == e) return PYKEYS[i].s;
  // lettres : les numéros d'événement sautent une case après q et v
  static const ev_t LOW[26] = {K_LOWER_A, K_LOWER_B, K_LOWER_C, K_LOWER_D, K_LOWER_E, K_LOWER_F, K_LOWER_G,
                               K_LOWER_H, K_LOWER_I, K_LOWER_J, K_LOWER_K, K_LOWER_L, K_LOWER_M, K_LOWER_N,
                               K_LOWER_O, K_LOWER_P, K_LOWER_Q, K_LOWER_R, K_LOWER_S, K_LOWER_T, K_LOWER_U,
                               K_LOWER_V, K_LOWER_W, K_LOWER_X, K_LOWER_Y, K_LOWER_Z};
  static const ev_t UP[26] = {K_UPPER_A, K_UPPER_B, K_UPPER_C, K_UPPER_D, K_UPPER_E, K_UPPER_F, K_UPPER_G,
                              K_UPPER_H, K_UPPER_I, K_UPPER_J, K_UPPER_K, K_UPPER_L, K_UPPER_M, K_UPPER_N,
                              K_UPPER_O, K_UPPER_P, K_UPPER_Q, K_UPPER_R, K_UPPER_S, K_UPPER_T, K_UPPER_U,
                              K_UPPER_V, K_UPPER_W, K_UPPER_X, K_UPPER_Y, K_UPPER_Z};
  for (int i = 0; i < 26; i++) {
    if (LOW[i] == e) { one[0] = 'a' + i; one[1] = 0; return one; }
    if (UP[i] == e) { one[0] = 'A' + i; one[1] = 0; return one; }
  }
  return NULL;
}

/* ---------- boîte à outils ---------- */

typedef struct {
  const char *label, *ins;
} cat_item_t;

#define ITEMS(a) a, (int)(sizeof a / sizeof a[0])

static const cat_item_t CAT_LOOPS[] = {
    {"for i in range(n):", "for i in range(n):\n  "},
    {"for i in range(a, b):", "for i in range(a, b):\n  "},
    {"for i in range(a, b, pas):", "for i in range(a, b, pas):\n  "},
    {"for x in liste:", "for x in liste:\n  "},
    {"while condition:", "while condition:\n  "},
    {"if condition:", "if condition:\n  "},
    {"if ... else", "if condition:\n  \nelse:\n  "},
    {"if ... elif ... else", "if condition:\n  \nelif condition:\n  \nelse:\n  "},
    {"def fonction(x):", "def fonction(x):\n  "},
    {"return", "return "}, {"break", "break"}, {"continue", "continue"}, {"pass", "pass"},
    {"and", " and "}, {"or", " or "}, {"not", "not "}, {"in", " in "},
    {"True", "True"}, {"False", "False"}, {"None", "None"},
};
static const cat_item_t CAT_MODULES[] = {
    {"from math import *", "from math import *\n"},
    {"from random import *", "from random import *\n"},
    {"from kandinsky import *", "from kandinsky import *\n"},
    {"from turtle import *", "from turtle import *\n"},
    {"from matplotlib.pyplot import *", "from matplotlib.pyplot import *\n"},
    {"from ion import *", "from ion import *\n"},
    {"from time import *", "from time import *\n"},
    {"import cmath", "import cmath\n"},
};
static const cat_item_t CAT_MATH[] = {
    {"sqrt(x)", "sqrt("}, {"pi", "pi"}, {"e", "e"}, {"exp(x)", "exp("}, {"log(x)", "log("},
    {"log10(x)", "log10("}, {"log2(x)", "log2("}, {"sin(x)", "sin("}, {"cos(x)", "cos("},
    {"tan(x)", "tan("}, {"asin(x)", "asin("}, {"acos(x)", "acos("}, {"atan(x)", "atan("},
    {"atan2(y, x)", "atan2("}, {"floor(x)", "floor("}, {"ceil(x)", "ceil("}, {"trunc(x)", "trunc("},
    {"fabs(x)", "fabs("}, {"factorial(n)", "factorial("}, {"degrees(x)", "degrees("},
    {"radians(x)", "radians("}, {"x // y", "//"}, {"x % y", "%"}, {"abs(x)", "abs("},
    {"round(x, n)", "round("}, {"gamma(x)", "gamma("}, {"erf(x)", "erf("},
};
static const cat_item_t CAT_RANDOM[] = {
    {"randint(a, b)", "randint("}, {"random()", "random()"}, {"uniform(a, b)", "uniform("},
    {"randrange(n)", "randrange("}, {"choice(liste)", "choice("}, {"seed(n)", "seed("},
    {"getrandbits(k)", "getrandbits("},
};
static const cat_item_t CAT_DRAW[] = {
    {"fill_rect(x, y, l, h, c)", "fill_rect("}, {"set_pixel(x, y, c)", "set_pixel("},
    {"get_pixel(x, y)", "get_pixel("}, {"draw_string(t, x, y)", "draw_string("},
    {"color(r, g, b)", "color("}, {"'red'", "'red'"}, {"'blue'", "'blue'"}, {"'green'", "'green'"},
    {"'yellow'", "'yellow'"}, {"'black'", "'black'"}, {"'white'", "'white'"},
};
static const cat_item_t CAT_TURTLE[] = {
    {"forward(d)", "forward("}, {"backward(d)", "backward("}, {"right(a)", "right("},
    {"left(a)", "left("}, {"goto(x, y)", "goto("}, {"setheading(a)", "setheading("},
    {"circle(r)", "circle("}, {"penup()", "penup()"}, {"pendown()", "pendown()"},
    {"color(c)", "color("}, {"pensize(n)", "pensize("}, {"speed(n)", "speed("},
    {"position()", "position()"}, {"heading()", "heading()"}, {"hideturtle()", "hideturtle()"},
    {"showturtle()", "showturtle()"}, {"reset()", "reset()"},
};
static const cat_item_t CAT_PLOT[] = {
    {"plot(x, y)", "plot("}, {"scatter(x, y)", "scatter("}, {"bar(x, h)", "bar("},
    {"hist(x)", "hist("}, {"axis([a, b, c, d])", "axis("}, {"text(x, y, t)", "text("},
    {"arrow(x, y, dx, dy)", "arrow("}, {"grid()", "grid()"}, {"show()", "show()"},
};
static const cat_item_t CAT_IO[] = {
    {"print(x)", "print("}, {"input(\"?\")", "input("}, {"keydown(k)", "keydown("},
    {"KEY_OK", "KEY_OK"}, {"KEY_EXE", "KEY_EXE"}, {"KEY_LEFT", "KEY_LEFT"}, {"KEY_RIGHT", "KEY_RIGHT"},
    {"KEY_UP", "KEY_UP"}, {"KEY_DOWN", "KEY_DOWN"}, {"sleep(s)", "sleep("}, {"monotonic()", "monotonic()"},
};
static const cat_item_t CAT_LISTS[] = {
    {"len(l)", "len("}, {"l.append(x)", ".append("}, {"l.insert(i, x)", ".insert("},
    {"l.pop()", ".pop()"}, {"l.remove(x)", ".remove("}, {"l.sort()", ".sort()"},
    {"sorted(l)", "sorted("}, {"sum(l)", "sum("}, {"min(l)", "min("}, {"max(l)", "max("},
    {"list(range(n))", "list(range("}, {"[x for x in l]", "[x for x in l]"}, {"str(x)", "str("},
    {"int(x)", "int("}, {"float(x)", "float("}, {"type(x)", "type("}, {"t.split()", ".split()"},
};
static const cat_item_t CAT_CHARS[] = {
    {"#", "#"}, {"'", "'"}, {"\\", "\\"}, {"==", "=="}, {"!=", "!="}, {"<=", "<="}, {">=", ">="},
    {"&", "&"}, {"|", "|"}, {"^", "^"}, {"~", "~"}, {"@", "@"}, {"$", "$"},
};

typedef struct {
  const char *name;
  const cat_item_t *items;
  int n;
} category_t;

static const category_t CATS[] = {
    {"Boucles et tests", ITEMS(CAT_LOOPS)},  {"Modules", ITEMS(CAT_MODULES)},
    {"Maths (math)", ITEMS(CAT_MATH)},        {"Hasard (random)", ITEMS(CAT_RANDOM)},
    {"Dessin (kandinsky)", ITEMS(CAT_DRAW)}, {"Tortue (turtle)", ITEMS(CAT_TURTLE)},
    {"Graphiques (pyplot)", ITEMS(CAT_PLOT)}, {"Clavier et temps", ITEMS(CAT_IO)},
    {"Listes et textes", ITEMS(CAT_LISTS)},  {"Caract" E_GRAVE "res", ITEMS(CAT_CHARS)},
};

// Choix dans la boîte à outils ; NULL si annulé
static const char *toolbox(void) {
  static int cat = 0;
  const char *names[sizeof CATS / sizeof CATS[0]];
  int nc = (int)(sizeof CATS / sizeof CATS[0]);
  for (int i = 0; i < nc; i++) names[i] = CATS[i].name;
  for (;;) {
    g_menu_sub = true;
    int c = menu("Outils Python", names, nc, cat);
    if (c < 0) return NULL;
    cat = c;
    const char *labels[32];
    for (int i = 0; i < CATS[c].n; i++) labels[i] = CATS[c].items[i].label;
    int k = menu(CATS[c].name, labels, CATS[c].n, 0);
    if (k >= 0) return CATS[c].items[k].ins;
  }
}

/* ---------- scripts dans le stockage ---------- */

static int nscripts(void) { return plat_count("py"); }

static void script_name(int i, char *out) {
  if (!plat_name_at("py", i, out, 32)) out[0] = 0;
}

const char *py_app_script(const char *name, size_t *len) {
  int n;
  const char *r = plat_record(name, "py", &n);
  if (!r || n < 1) return NULL;
  *len = (size_t)(n - 1);
  return r + 1;
}

static bool auto_import(const char *name) {
  int n;
  const char *r = plat_record(name, "py", &n);
  return r && n >= 1 && r[0] == 1;
}

static bool valid_name(const char *s) {
  if (!s[0] || strlen(s) > 24) return false;
  if (!((s[0] >= 'a' && s[0] <= 'z') || (s[0] >= 'A' && s[0] <= 'Z') || s[0] == '_')) return false;
  for (const char *p = s; *p; p++)
    if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '_')) return false;
  return true;
}

static bool save_script(const char *name, char flag, const char *text, int len) {
  // le texte est déjà à SRC + 1 quand il vient de l'éditeur
  if (text != SRC + 1) memmove(SRC + 1, text, len);
  SRC[0] = flag;
  if (!plat_save(name, "py", SRC, len + 1)) {
    message("M" E_AIGU "moire pleine : script non enregistr" E_AIGU);
    return false;
  }
  return true;
}

static const char EX1[] =
    "from math import *\n\n"
    "def carres(n):\n"
    "  for i in range(1, n + 1):\n"
    "    print(i, \"au carre :\", i ** 2)\n\n"
    "def hypotenuse(a, b):\n"
    "  return sqrt(a ** 2 + b ** 2)\n\n"
    "carres(5)\n"
    "print(\"hypotenuse(3, 4) =\", hypotenuse(3, 4))\n";
static const char EX2[] =
    "from kandinsky import *\n\n"
    "def damier(taille):\n"
    "  jaune = color(245, 184, 11)\n"
    "  for i in range(0, 320, taille):\n"
    "    for j in range(0, 222, taille):\n"
    "      if (i // taille + j // taille) % 2 == 0:\n"
    "        fill_rect(i, j, taille, taille, jaune)\n"
    "  draw_string(\"Lyra\", 140, 100)\n\n"
    "damier(20)\n";
static const char EX3[] =
    "from turtle import *\n\n"
    "def etoile(cote):\n"
    "  for i in range(5):\n"
    "    forward(cote)\n"
    "    right(144)\n\n"
    "penup()\n"
    "goto(-50, 15)\n"
    "pendown()\n"
    "color(\"orange\")\n"
    "pensize(2)\n"
    "etoile(100)\n";

static void create_examples(void) {
  if (nscripts() > 0) return;
  save_script("exemple", 1, EX1, (int)strlen(EX1));
  save_script("damier", 0, EX2, (int)strlen(EX2));
  save_script("etoile", 0, EX3, (int)strlen(EX3));
}

/* ---------- console : lignes ---------- */

/* Police Python (Paramètres) : petite (7 × 14) ou grande (10 × 18). Une ligne
 * de texte tient dans BAND (320 × 18 points au plus). */
#define PY_BIG (!g_settings.py_small)
#define PY_FW (PY_BIG ? FONT_LW : FONT_SW)
#define PY_FH (PY_BIG ? FONT_LH : FONT_SH)
#define PY_TY (PY_BIG ? 0 : 1)  // décalage du texte dans sa ligne
#define CON_RH (PY_BIG ? 18 : 17)
#define CON_ROWS (PY_BIG ? 12 : 13)
#define COLS (PY_BIG ? 31 : 45)

static int s_ctot;        // lignes écrites depuis le début
static bool s_open;       // la dernière ligne peut encore recevoir du texte
static int s_ow;          // caractères sur la ligne ouverte
static bool s_canvas;     // le programme a dessiné : la console est cachée
static bool s_busy;       // un programme tourne
static uint32_t s_painted;
static bool s_need_restart;

static void con_clear(void) {
  s_ctot = 0;
  s_open = false;
  s_ow = 0;
}

static char *con_line(int i) { return CON[i % CON_N]; }

static void con_newline(char kind) {
  char *l = con_line(s_ctot++);
  l[0] = kind;
  l[1] = 0;
  s_open = true;
  s_ow = 0;
}

static void con_put(const char *s, size_t n, char kind) {
  for (size_t i = 0; i < n; i++) {
    char c = s[i];
    if (c == '\r') continue;
    if (c == '\n') {
      if (!s_open) con_newline(kind);
      s_open = false;
      continue;
    }
    if (c == '\t') c = ' ';
    if (!s_open) con_newline(kind);
    char *l = con_line(s_ctot - 1);
    size_t len = strlen(l + 1);
    bool cont = ((unsigned char)c & 0xC0) == 0x80;
    if (!cont && (s_ow >= COLS || len + 5 >= CON_W)) {
      con_newline(kind);
      l = con_line(s_ctot - 1);
      len = 0;
    }
    l[1 + len] = c;
    l[2 + len] = 0;
    if (!cont) s_ow++;
  }
}

static void con_close(void) { s_open = false; }

/* ---------- console : affichage ---------- */

typedef struct {
  const char *prefix;
  const char *buf;
  int cur;  // position du curseur dans buf (octets)
  bool caret;
} input_row_t;

static int glyphs(const char *s, int bytes) {
  int n = 0;
  for (int i = 0; i < bytes && s[i]; i++) n += ((unsigned char)s[i] & 0xC0) != 0x80;
  return n;
}

static const char *skip_glyphs(const char *s, int n) {
  while (*s && n > 0) {
    s++;
    while (((unsigned char)*s & 0xC0) == 0x80) s++;
    n--;
  }
  return s;
}

static void draw_input(const input_row_t *in, int y, color_t bg) {
  int pw = text_w(in->prefix, PY_BIG);
  text(in->prefix, 4, y + PY_TY, PY_BIG, C_ACC_D, bg);
  int cols = (SCR_W - 8 - pw) / PY_FW - 1;
  int cc = glyphs(in->buf, in->cur), first = cc > cols ? cc - cols : 0;
  const char *vis = skip_glyphs(in->buf, first);
  char b[LINE_MAX + 1];
  int k = 0;
  const char *p = vis;
  for (int g = 0; *p && g < cols + 1; g++) {
    do b[k++] = *p++;
    while (((unsigned char)*p & 0xC0) == 0x80);
  }
  b[k] = 0;
  text(b, 4 + pw, y + PY_TY, PY_BIG, C_INK, bg);
  if (in->caret) fill(4 + pw + (cc - first) * PY_FW, y + PY_TY, 2, PY_FH, C_INK);
}

static void con_paint(const input_row_t *in) {
  int total = s_ctot - (s_ctot > CON_N ? s_ctot - CON_N : 0);
  int rows_in = in ? 1 : 0;
  int first = s_ctot - total;
  if (total + rows_in > CON_ROWS) first = s_ctot - (CON_ROWS - rows_in);
  fill(0, SB_H, SCR_W, 1, C_WHITE);
  for (int r = 0; r < CON_ROWS; r++) {
    int y = SB_H + 1 + r * CON_RH, i = first + r;
    ui_band(BAND, 0, y, SCR_W, CON_RH);
    fill(0, y, SCR_W, CON_RH, C_WHITE);
    if (i < s_ctot) {
      const char *l = con_line(i);
      if (l[0] == 1) {
        text(l + 1, 4, y + PY_TY, PY_BIG, C_ACC_D, C_WHITE);
        // la saisie elle-même en noir, après l'invite
        int pl = (l[1] == '>' || l[1] == '.') ? 4 : 0;
        if (pl) text(l + 1 + pl, 4 + pl * PY_FW, y + PY_TY, PY_BIG, C_INK, C_WHITE);
      } else {
        text(l + 1, 4, y + PY_TY, PY_BIG, C_INK, C_WHITE);
      }
    } else if (in && i == s_ctot) {
      draw_input(in, y, C_WHITE);
    }
    ui_band_push();
  }
  s_painted = plat_millis();
}

void py_app_out(const char *s, size_t n) {
  con_put(s, n, 0);
  if (!s_canvas && plat_millis() - s_painted > 80) con_paint(NULL);
}

void py_app_canvas(void) {
  if (s_canvas) return;
  s_canvas = true;
  fill(0, SB_H, SCR_W, SCR_H - SB_H, C_WHITE);
}

bool py_app_canvas_on(void) { return s_canvas; }

/* ---------- console : saisie d'une ligne ---------- */

static int prev_char(const char *b, int p) {
  if (p <= 0) return 0;
  p--;
  while (p > 0 && ((unsigned char)b[p] & 0xC0) == 0x80) p--;
  return p;
}

static int next_char(const char *b, int len, int p) {
  if (p >= len) return len;
  p++;
  while (p < len && ((unsigned char)b[p] & 0xC0) == 0x80) p++;
  return p;
}

static void line_insert(char *b, int *len, int *cur, int max, const char *s) {
  int n = (int)strlen(s);
  const char *nl = strchr(s, '\n');  // une seule ligne dans la console
  if (nl) n = (int)(nl - s);
  if (*len + n > max) return;
  memmove(b + *cur + n, b + *cur, *len - *cur + 1);
  memcpy(b + *cur, s, n);
  *len += n;
  *cur += n;
}

enum { LE_EXE, LE_BACK };

// Saisie sur la dernière ligne de la console ; hist : flèches pour rappeler les saisies
static int line_edit(const char *prefix, char *b, int max, bool hist) {
  int len = (int)strlen(b), cur = len, h = PS->nhist;
  bool caret = true;
  for (;;) {
    input_row_t in = {prefix, b, cur, caret};
    con_paint(&in);
    ev_t e = next_event(500);
    if (e == EV_NONE) { caret = !caret; continue; }
    caret = true;
    if (e == K_SHIFT || e == K_ALPHA || e == K_ALPHA_LOCK) { title("PYTHON"); continue; }
    if (e == K_EXE || e == K_OK) return LE_EXE;
    if (e == K_BACK) return LE_BACK;
    if (e == K_LEFT) cur = prev_char(b, cur);
    else if (e == K_RIGHT) cur = next_char(b, len, cur);
    else if (e == K_SHIFT_LEFT) cur = 0;
    else if (e == K_SHIFT_RIGHT) cur = len;
    else if (e == K_BACKSPACE) {
      if (cur > 0) {
        int p = prev_char(b, cur);
        memmove(b + p, b + cur, len - cur + 1);
        len -= cur - p;
        cur = p;
      }
    } else if (e == K_CLEAR) {
      b[0] = 0;
      len = cur = 0;
    } else if (hist && (e == K_UP || e == K_DOWN)) {
      int n = PS->nhist;
      if (e == K_UP && h > 0) h--;
      else if (e == K_DOWN && h < n) h++;
      if (h < n) strcpy(b, PS->hist[h]);
      else b[0] = 0;
      len = cur = (int)strlen(b);
    } else if (e == K_TOOLBOX) {
      const char *s = toolbox();
      title("PYTHON");
      if (s) line_insert(b, &len, &cur, max, s);
    } else {
      const char *s = key_text(e);
      if (s) line_insert(b, &len, &cur, max, s);
    }
  }
}

int py_app_input(char *buf, int max) {
  // l'invite écrite par input() est sur la ligne ouverte : elle sert de préfixe
  char prefix[CON_W] = "";
  if (s_open && s_ctot > 0) {
    strcpy(prefix, con_line(s_ctot - 1) + 1);
    s_ctot--;
    s_open = false;
  }
  if (s_canvas) {
    s_canvas = false;
    title("PYTHON");
  }
  buf[0] = 0;
  int r = line_edit(prefix, buf, max - 1, false);
  con_put(prefix, strlen(prefix), 0);
  if (r == LE_BACK) {
    con_close();
    return -1;
  }
  con_put(buf, strlen(buf), 0);
  con_close();
  return (int)strlen(buf);
}

/* ---------- console : exécution ---------- */

static char s_top_marker;  // repère du haut de la pile (fixé à l'entrée)
static char *s_stack_top;

static void vm_start(void) {
  if (lyra_py_running()) return;
#ifdef PLATFORM_DEVICE
  size_t limit = 22 * 1024;
#else
  size_t limit = 256 * 1024;
#endif
  lyra_py_start((char *)g_fb + HEAP_OFF, HEAP_SIZE, s_stack_top, limit);
  s_need_restart = false;
}

static void wait_release(void) {
  // la touche retour peut encore être enfoncée après une interruption
  while (plat_key_down(K_BACK)) plat_msleep(10);
  while (next_event(0) != EV_NONE) {
  }
}

static void run(const char *src, bool single) {
  s_busy = true;
  s_canvas = false;
  con_paint(NULL);
  lyra_py_exec(src, single);
  s_busy = false;
  con_close();
  if (s_canvas) {
    // le dessin reste affiché jusqu'à l'appui sur une touche
    ev_t e;
    do e = next_event(-1);
    while (e == K_SHIFT || e == K_ALPHA || e == K_ALPHA_LOCK);
    s_canvas = false;
    title("PYTHON");
  }
  wait_release();
}

static void import_auto(void) {
  int n = nscripts();
  char name[32], line[64];
  for (int i = 0; i < n; i++) {
    script_name(i, name);
    if (!name[0] || !auto_import(name)) continue;
    snprintf(line, sizeof line, "from %s import *", name);
    run(line, false);
  }
}

static void console_reset(void) {
  lyra_py_stop();
  con_clear();
  vm_start();
  import_auto();
}

static void hist_add(const char *s) {
  if (!s[0]) return;
  if (PS->nhist > 0 && !strcmp(PS->hist[PS->nhist - 1], s)) return;
  if (PS->nhist == NHIST) {
    memmove(PS->hist[0], PS->hist[1], sizeof PS->hist[0] * (NHIST - 1));
    PS->nhist--;
  }
  strcpy(PS->hist[PS->nhist++], s);
}

static int indent_of(const char *s) {
  int n = 0;
  while (s[n] == ' ') n++;
  return n;
}

static void console(const char *script) {
  title("PYTHON");
  if (!lyra_py_running() || s_need_restart || script) console_reset();
  if (script) {
    char line[64];
    snprintf(line, sizeof line, "from %s import *", script);
    con_put(">>> ", 4, 1);
    con_put(line, strlen(line), 1);
    con_close();
    run(line, false);
  }
  char *block = BLOCK;
  block[0] = 0;
  char b[LINE_MAX + 1] = "";
  for (;;) {
    bool more = block[0] != 0;
    int r = line_edit(more ? "... " : ">>> ", b, LINE_MAX, true);
    if (r == LE_BACK) {
      if (more) {  // abandon du bloc en cours
        block[0] = 0;
        b[0] = 0;
        con_put("\n", 1, 0);
        continue;
      }
      return;
    }
    // une ligne faite seulement d'espaces termine le bloc
    if (strspn(b, " ") == strlen(b)) b[0] = 0;
    // écho de la saisie
    con_put(more ? "... " : ">>> ", 4, 1);
    con_put(b, strlen(b), 1);
    con_close();
    hist_add(b);
    size_t bl = strlen(block);
    if (bl + strlen(b) + 2 >= BLOCK_MAX) {
      con_put("Bloc trop long\n", 15, 0);
      block[0] = 0;
      b[0] = 0;
      continue;
    }
    if (bl) block[bl++] = '\n';
    strcpy(block + bl, b);
    int ind = indent_of(b);
    size_t lb = strlen(b);
    bool colon = lb > 0 && b[lb - 1] == ':';
    if (lyra_py_incomplete(block)) {
      // suite du bloc : même retrait, ou plus après « : »
      int n = colon ? ind + 2 : ind;
      if (!b[0]) n = 0;
      memset(b, ' ', n);
      b[n] = 0;
      continue;
    }
    if (strspn(block, " \n") != strlen(block)) run(block, true);
    block[0] = 0;
    b[0] = 0;
  }
}

/* ---------- éditeur ---------- */

#define ED_ROWS (PY_BIG ? 12 : 14)
#define ED_RH (PY_BIG ? 18 : 15)
#define ED_COLS (PY_BIG ? 31 : 45)

static int s_len, s_cur, s_vtop, s_hx;
static bool s_dirty;

static void editor_save(void) {
  if (!s_dirty || !PS->cur[0]) return;
  char flag = auto_import(PS->cur) ? 1 : 0;
  if (save_script(PS->cur, flag, SRC + 1, s_len)) {
    s_dirty = false;
    s_need_restart = true;
  }
}

static void leave_hook(void) {
  if (PS->screen == 1) editor_save();
}

static char *T(void) { return SRC + 1; }

static int line_start(int p) {
  while (p > 0 && T()[p - 1] != '\n') p--;
  return p;
}

static int line_end(int p) {
  while (p < s_len && T()[p] != '\n') p++;
  return p;
}

static int line_of(int p) {
  int n = 0;
  for (int i = 0; i < p; i++) n += T()[i] == '\n';
  return n;
}

static int line_pos(int line) {
  int p = 0;
  while (line > 0 && p < s_len) {
    if (T()[p] == '\n') line--;
    p++;
  }
  return line > 0 ? s_len : p;
}

static bool is_ident(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
         ((unsigned char)c >= 0x80);
}

static const char *const KEYWORDS[] = {
    "False", "None", "True", "and", "as", "assert", "break", "class", "continue", "def", "del",
    "elif", "else", "except", "finally", "for", "from", "global", "if", "import", "in", "is",
    "lambda", "nonlocal", "not", "or", "pass", "raise", "return", "try", "while", "with", "yield"};
static const char *const BUILTINS[] = {
    "print", "input", "range", "len", "int", "float", "str", "list", "abs", "round", "min",
    "max", "sum", "sorted", "type", "dict", "tuple", "set", "bool", "enumerate", "zip", "map"};

static bool in_list(const char *w, int n, const char *const *list, int count) {
  for (int i = 0; i < count; i++)
    if ((int)strlen(list[i]) == n && !strncmp(list[i], w, n)) return true;
  return false;
}

// Couleur de chaque octet d'une ligne
static void colorize(const char *s, int n, color_t *col) {
  int i = 0;
  while (i < n) {
    char c = s[i];
    if (c == '#') {
      while (i < n) col[i++] = C_COMMENT;
    } else if (c == '"' || c == '\'') {
      char q = c;
      col[i++] = C_STRING;
      while (i < n) {
        char d = s[i];
        col[i++] = C_STRING;
        if (d == '\\' && i < n) { col[i++] = C_STRING; continue; }
        if (d == q) break;
      }
    } else if ((c >= '0' && c <= '9') && (i == 0 || !is_ident(s[i - 1]))) {
      while (i < n && (is_ident(s[i]) || s[i] == '.')) col[i++] = C_NUMBER;
    } else if (is_ident(c)) {
      int j = i;
      while (j < n && is_ident(s[j])) j++;
      color_t k = C_INK;
      if (in_list(s + i, j - i, KEYWORDS, (int)(sizeof KEYWORDS / sizeof KEYWORDS[0]))) k = C_KEYWORD;
      else if (j < n && s[j] == '(' && in_list(s + i, j - i, BUILTINS, (int)(sizeof BUILTINS / sizeof BUILTINS[0])))
        k = C_BUILTIN;
      while (i < j) col[i++] = k;
    } else {
      col[i++] = C_INK;
    }
  }
}

static void editor_paint(bool caret) {
  int cl = line_of(s_cur), ls = line_start(s_cur);
  int ccol = glyphs(T() + ls, s_cur - ls);
  if (cl < s_vtop) s_vtop = cl;
  if (cl >= s_vtop + ED_ROWS) s_vtop = cl - ED_ROWS + 1;
  if (ccol < s_hx) s_hx = ccol;
  if (ccol >= s_hx + ED_COLS - 1) s_hx = ccol - ED_COLS + 2;
  int p = line_pos(s_vtop);
  for (int r = 0; r < ED_ROWS; r++) {
    int y = SB_H + 2 + r * ED_RH, line = s_vtop + r;
    bool here = line == cl;
    color_t bg = here ? C_ACC_LL : C_WHITE;
    ui_band(BAND, 0, y, SCR_W, ED_RH);
    fill(0, y, SCR_W, ED_RH, bg);
    if (p <= s_len && (line == 0 || p > 0 || s_len == 0) && !(p == s_len && line > line_of(s_len))) {
      int e = line_end(p);
      color_t col[256];
      int n = e - p > 255 ? 255 : e - p;
      colorize(T() + p, n, col);
      // tracé caractère par caractère à partir de la colonne s_hx
      int g = 0, i = 0;
      while (i < n) {
        int k = next_char(T() + p, n, i) - i;
        if (g >= s_hx && g < s_hx + ED_COLS) {
          char ch[5];
          memcpy(ch, T() + p + i, k);
          ch[k] = 0;
          text(ch, 2 + (g - s_hx) * PY_FW, y + PY_TY, PY_BIG, col[i], bg);
        }
        g++;
        i += k;
      }
      if (s_hx > 0) fill(0, y, 1, ED_RH, C_ACC);
      if (here && caret) fill(2 + (ccol - s_hx) * PY_FW - 1, y + PY_TY, 2, PY_FH, C_INK);
      p = e + 1;
    } else {
      p = s_len + 1;
    }
    ui_band_push();
  }
  int y = SB_H + 2 + ED_ROWS * ED_RH;
  fill(0, SB_H, SCR_W, 2, C_WHITE);
  fill(0, y, SCR_W, SCR_H - y, C_WHITE);
}

static void ed_insert_text(const char *s) {
  // retrait de la ligne courante répété après chaque saut de ligne
  int ls = line_start(s_cur), ind = indent_of(T() + ls);
  if (ind > s_cur - ls) ind = s_cur - ls;
  for (const char *p = s; *p; p++) {
    int need = *p == '\n' ? 1 + ind : 1;
    if (s_len + need >= SRC_MAX - 2) {
      message("Script trop long");
      return;
    }
    memmove(T() + s_cur + need, T() + s_cur, s_len - s_cur);
    T()[s_cur] = *p;
    if (*p == '\n') memset(T() + s_cur + 1, ' ', ind);
    s_cur += need;
    s_len += need;
  }
  s_dirty = true;
}

static void ed_newline(void) {
  int ls = line_start(s_cur), le = s_cur;
  int ind = indent_of(T() + ls);
  if (ind > le - ls) ind = le - ls;
  // après « : », un retrait de plus
  int k = le;
  while (k > ls && T()[k - 1] == ' ') k--;
  bool colon = k > ls && T()[k - 1] == ':';
  char b[64];
  b[0] = '\n';
  int n = ind + (colon ? 2 : 0);
  if (n > 60) n = 60;
  memset(b + 1, ' ', n);
  b[1 + n] = 0;
  // insertion sans répéter le retrait (déjà compté)
  int need = 1 + n;
  if (s_len + need >= SRC_MAX - 2) { message("Script trop long"); return; }
  memmove(T() + s_cur + need, T() + s_cur, s_len - s_cur);
  memcpy(T() + s_cur, b, need);
  s_cur += need;
  s_len += need;
  s_dirty = true;
}

static void ed_backspace(void) {
  if (s_cur == 0) return;
  int ls = line_start(s_cur), col = s_cur - ls;
  int del = s_cur - prev_char(T(), s_cur);
  // dans le retrait, on recule de deux espaces
  if (col >= 2 && indent_of(T() + ls) >= col && col % 2 == 0) del = 2;
  memmove(T() + s_cur - del, T() + s_cur, s_len - s_cur);
  s_cur -= del;
  s_len -= del;
  s_dirty = true;
}

static void ed_vertical(int dl) {
  int cl = line_of(s_cur), ls = line_start(s_cur);
  int col = glyphs(T() + ls, s_cur - ls);
  int target = cl + dl, last = line_of(s_len);
  if (target < 0 || target > last) return;
  int p = line_pos(target), e = line_end(p);
  const char *q = skip_glyphs(T() + p, col);
  int np = (int)(q - T());
  s_cur = np > e ? e : np;
}

static void editor(void) {
  int n;
  const char *r = plat_record(PS->cur, "py", &n);
  s_len = 0;
  if (r && n > 1) {
    s_len = n - 1 > SRC_MAX - 2 ? SRC_MAX - 2 : n - 1;
    memmove(T(), r + 1, s_len);
  }
  s_cur = 0;
  s_vtop = s_hx = 0;
  s_dirty = false;
  PS->screen = 1;
  g_leave_hook = leave_hook;
  char t[48];
  snprintf(t, sizeof t, "%s.py", PS->cur);
  title(t);
  bool caret = true;
  for (;;) {
    editor_paint(caret);
    ev_t e = next_event(500);
    if (e == EV_NONE) { caret = !caret; continue; }
    caret = true;
    if (e == K_SHIFT || e == K_ALPHA || e == K_ALPHA_LOCK) { title(t); continue; }
    if (e == K_BACK) break;
    if (e == K_LEFT) s_cur = prev_char(T(), s_cur);
    else if (e == K_RIGHT) s_cur = next_char(T(), s_len, s_cur);
    else if (e == K_UP) ed_vertical(-1);
    else if (e == K_DOWN) ed_vertical(1);
    else if (e == K_SHIFT_LEFT) s_cur = line_start(s_cur);
    else if (e == K_SHIFT_RIGHT) s_cur = line_end(s_cur);
    else if (e == K_SHIFT_UP) s_cur = 0;
    else if (e == K_SHIFT_DOWN) s_cur = s_len;
    else if (e == K_EXE || e == K_OK) ed_newline();
    else if (e == K_BACKSPACE) ed_backspace();
    else if (e == K_CLEAR) {  // efface la ligne
      int a = line_start(s_cur), b = line_end(s_cur);
      if (b < s_len) b++;
      else if (a > 0) a--;
      memmove(T() + a, T() + b, s_len - b);
      s_len -= b - a;
      s_cur = a > s_len ? s_len : a;
      s_dirty = true;
    } else if (e == K_TOOLBOX) {
      const char *s = toolbox();
      title(t);
      if (s) ed_insert_text(s);
    } else {
      const char *s = key_text(e);
      if (s) ed_insert_text(s);
    }
  }
  editor_save();
  g_leave_hook = NULL;
  PS->screen = 0;
}

/* ---------- liste des scripts ---------- */

static void list_paint(void) {
  title("PYTHON");
  int n = nscripts(), rows = n + 1, sel = PS->lsel;
  fill(0, SB_H, SCR_W, SCR_H - SB_H, C_BG2);
  const int rh = 26, top = SB_H + 6, maxr = 6;
  if (sel < rows) {
    if (sel < PS->ltop) PS->ltop = sel;
    if (sel >= PS->ltop + maxr) PS->ltop = sel - maxr + 1;
  }
  int shown = rows - PS->ltop < maxr ? rows - PS->ltop : maxr;
  fill_round(6, top - 1, SCR_W - 12, shown * rh + 2, 6, C_LINE);
  char name[32], b[48];
  for (int k = 0; k < shown; k++) {
    int i = PS->ltop + k, y = top + k * rh;
    bool s = i == sel;
    color_t bg = s ? C_ACC_L : C_WHITE;
    fill(7, y, SCR_W - 14, rh - 1, bg);
    if (s) fill(7, y, 3, rh - 1, C_ACC);
    if (i == n) {
      text("+ Ajouter un script", 16, y + 5, false, C_MUTED, bg);
      continue;
    }
    script_name(i, name);
    snprintf(b, sizeof b, "%s.py", name);
    text(b, 16, y + 4, true, C_INK, bg);
    if (auto_import(name)) text_right("import auto", SCR_W - 16, y + 6, false, C_MUTED, bg);
  }
  // bouton de la console
  int y = SCR_H - 44;
  bool s = sel == rows;
  fill_round(6, y, SCR_W - 12, 30, 8, s ? C_ACC : C_ACC_L);
  text_center("Console d'ex" E_AIGU "cution", SCR_W / 2, y + 6, true, C_INK, s ? C_ACC : C_ACC_L);
  text("OK : ouvrir   outils : options", 6, SCR_H - 13, false, C_MUTED, C_BG2);
  char fr[24];
  snprintf(fr, sizeof fr, "%d Ko libres", plat_free_space() / 1024);
  text_right(fr, SCR_W - 6, SCR_H - 13, false, C_MUTED, C_BG2);
}

static bool ask_name(const char *prefill, char *out) {
  char b[32];
  strcpy(b, prefill);
  for (;;) {
    if (!edit_bottom("Nom : ", b, 25, list_paint)) return false;
    char *dot = strstr(b, ".py");
    if (dot && !dot[3]) *dot = 0;
    if (!valid_name(b)) {
      message("Lettres, chiffres et _ seulement");
      list_paint();
      continue;
    }
    if (plat_record(b, "py", &(int){0}) && strcmp(b, prefill)) {
      message("Ce nom est d" E_AIGU "j" A_GRAVE " pris");
      list_paint();
      continue;
    }
    strcpy(out, b);
    return true;
  }
}

static void new_script(void) {
  char name[32];
  char def[32] = "script";
  for (int k = 1; k < 100; k++) {
    snprintf(def, sizeof def, "script%d", k);
    if (!plat_record(def, "py", &(int){0})) break;
  }
  if (!ask_name(def, name)) return;
  if (!save_script(name, 1, "", 0)) return;
  s_need_restart = true;
  strcpy(PS->cur, name);
  int n = nscripts();
  char b[32];
  for (int i = 0; i < n; i++) {
    script_name(i, b);
    if (!strcmp(b, name)) PS->lsel = i;
  }
  editor();
}

static void options(const char *name) {
  char a[48];
  snprintf(a, sizeof a, "Importation automatique : %s", auto_import(name) ? "oui" : "non");
  const char *const items[] = {"Ex" E_AIGU "cuter le script", "Modifier", "Renommer", a, "Supprimer"};
  int c = menu(name, items, 5, 0);
  if (c == 0) {
    PS->screen = 2;
    console(name);
    PS->screen = 0;
  } else if (c == 1) {
    strcpy(PS->cur, name);
    editor();
  } else if (c == 2) {
    char nn[32];
    if (ask_name(name, nn) && strcmp(nn, name)) {
      if (!plat_rename(name, "py", nn)) message("Impossible de renommer");
      s_need_restart = true;
    }
  } else if (c == 3) {
    int n;
    const char *r = plat_record(name, "py", &n);
    if (r && n >= 1 && n <= SRC_MAX) {
      memmove(SRC, r, n);
      SRC[0] = SRC[0] == 1 ? 0 : 1;
      plat_save(name, "py", SRC, n);
      s_need_restart = true;
    }
  } else if (c == 4) {
    const char *const yn[] = {"Supprimer", "Annuler"};
    char q[64];
    snprintf(q, sizeof q, "Supprimer le script\n%s.py ?", name);
    if (alert(q, yn, 2, 1) == 0) {
      plat_remove(name, "py");
      s_need_restart = true;
    }
  }
}

/* ---------- application ---------- */

void app_python(void) {
  char top;
  s_stack_top = &top;
  (void)s_top_marker;
  ui_begin_direct();
  text_mono(true);  // code et console en chasse fixe
  lyra_py_forget();
  con_clear();
  s_need_restart = false;
  if (!app_load("python", sizeof(py_state_t)) || !PS->init) {
    memset(PS, 0, sizeof *PS);
    PS->init = true;
    create_examples();
  }
  PS->screen = 0;
  for (;;) {
    int n = nscripts();
    if (PS->lsel > n + 1) PS->lsel = n + 1;
    list_paint();
    ev_t e = next_event(-1);
    if (e == K_SHIFT || e == K_ALPHA || e == K_ALPHA_LOCK) continue;
    if (e == K_UP && PS->lsel > 0) PS->lsel--;
    else if (e == K_DOWN && PS->lsel < n + 1) PS->lsel++;
    else if (e == K_BACK) break;
    else if (PS->lsel == n + 1) {  // console
      if (e == K_OK || e == K_EXE) {
        PS->screen = 2;
        console(NULL);
        PS->screen = 0;
      }
    } else if (PS->lsel == n) {  // ajouter
      if (e == K_OK || e == K_EXE) new_script();
    } else {
      char name[32];
      script_name(PS->lsel, name);
      if (e == K_OK || e == K_EXE) {
        strcpy(PS->cur, name);
        editor();
      } else if (e == K_TOOLBOX) {
        options(name);
      } else if (e == K_BACKSPACE) {
        const char *const yn[] = {"Supprimer", "Annuler"};
        char q[64];
        snprintf(q, sizeof q, "Supprimer le script\n%s.py ?", name);
        if (alert(q, yn, 2, 1) == 0) {
          plat_remove(name, "py");
          s_need_restart = true;
        }
      }
    }
  }
  lyra_py_stop();
}
