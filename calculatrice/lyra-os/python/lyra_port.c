// Lyra : adaptation de MicroPython (démarrage, exécution, sorties, saisie, imports).
#include <setjmp.h>
#include <string.h>

#include "py/builtin.h"
#include "py/compile.h"
#include "py/gc.h"
#include "py/lexer.h"
#include "py/mperrno.h"
#include "py/mphal.h"
#include "py/repl.h"
#include "py/runtime.h"
#include "py/stackctrl.h"
#include "shared/readline/readline.h"
#include "shared/runtime/gchelper.h"

#include "../src/plat.h"
#include "lyra_py.h"

#define KEY_BACK 5
#define KEY_HOME 6
#define KEY_TERMINATION 217

static bool s_on = false;

void lyra_py_start(void *heap, size_t heap_size, void *stack_top, size_t stack_limit) {
  mp_stack_set_top(stack_top);
  mp_stack_set_limit(stack_limit);
  gc_init(heap, (char *)heap + heap_size);
  MP_STATE_THREAD(nlr_top) = NULL;
  mp_init();
  s_on = true;
}

void lyra_py_stop(void) {
  if (s_on) mp_deinit();
  s_on = false;
}

bool lyra_py_running(void) { return s_on; }

void lyra_py_forget(void) { s_on = false; }

void lyra_py_exec(const char *src, bool single) {
  nlr_buf_t nlr;
  if (nlr_push(&nlr) == 0) {
    mp_lexer_t *lex = mp_lexer_new_from_str_len(MP_QSTR__lt_stdin_gt_, src, strlen(src), 0);
    qstr source_name = lex->source_name;
    mp_parse_tree_t tree = mp_parse(lex, single ? MP_PARSE_SINGLE_INPUT : MP_PARSE_FILE_INPUT);
    mp_obj_t fun = mp_compile(&tree, source_name, single);
    mp_call_function_0(fun);
    nlr_pop();
  } else {
    mp_obj_print_exception(&mp_plat_print, MP_OBJ_FROM_PTR(nlr.ret_val));
  }
  MP_STATE_MAIN_THREAD(mp_pending_exception) = MP_OBJ_NULL;
}

bool lyra_py_incomplete(const char *src) { return mp_repl_continue_with_input(src); }

/* ---------- entrées et sorties ---------- */

void mp_hal_stdout_tx_strn_cooked(const char *str, size_t len) { py_app_out(str, len); }
mp_uint_t mp_hal_stdout_tx_strn(const char *str, size_t len) {
  py_app_out(str, len);
  return len;
}
void mp_hal_stdout_tx_str(const char *str) { py_app_out(str, strlen(str)); }

// L'interruption se fait par la touche retour (voir lyra_py_poll)
void mp_hal_set_interrupt_char(int c) { (void)c; }

int lyra_py_readline(vstr_t *line, const char *prompt) {
  (void)prompt;
  char buf[200];
  int n = py_app_input(buf, sizeof buf);
  if (n < 0) return CHAR_CTRL_C;
  vstr_add_strn(line, buf, n);
  return 0;
}

static void go_home(void) {
  extern jmp_buf g_home_jmp;
  s_on = false;
  longjmp(g_home_jmp, 1);
}

/* Touche retour : interruption ; touche maison : retour à l'accueil.
 * Appelée souvent par la machine virtuelle : le clavier est lu au plus
 * 50 fois par seconde. Les appuis faits pendant le programme sont lus aussi
 * comme événements (appuis brefs, touche marche/arrêt, simulateur). */
void lyra_py_poll(void) {
  static uint32_t last;
  uint32_t now = plat_millis();
  if (now - last < 20) return;
  last = now;
  if (plat_key_down(KEY_BACK)) {
    mp_sched_keyboard_interrupt();
    return;
  }
  if (plat_key_down(KEY_HOME)) go_home();
  int32_t t = 1;
  int e = plat_event(&t);
  if (e == KEY_BACK) mp_sched_keyboard_interrupt();
  else if (e == KEY_HOME) go_home();
  else if (e == KEY_TERMINATION) {  // fermeture du simulateur
    extern jmp_buf g_home_jmp;
    s_on = false;
    longjmp(g_home_jmp, 2);
  }
}

uint32_t lyra_py_random_seed(void) { return plat_millis() * 2654435761u + 12345u; }

/* ---------- import des scripts et des modules écrits en Python ---------- */

extern const char *const LYRA_PY_LIB[];  // nom, source, nom, source… puis NULL

static const char *find_source(const char *path, size_t *len) {
  for (int i = 0; LYRA_PY_LIB[i]; i += 2) {
    if (!strcmp(LYRA_PY_LIB[i], path)) {
      *len = strlen(LYRA_PY_LIB[i + 1]);
      return LYRA_PY_LIB[i + 1];
    }
  }
  size_t n = strlen(path);
  if (n < 4 || n > 40 || strcmp(path + n - 3, ".py") || strchr(path, '/')) return NULL;
  char name[48];
  memcpy(name, path, n - 3);
  name[n - 3] = 0;
  return py_app_script(name, len);
}

mp_import_stat_t mp_import_stat(const char *path) {
  size_t len;
  if (find_source(path, &len)) return MP_IMPORT_STAT_FILE;
  size_t n = strlen(path);
  for (int i = 0; LYRA_PY_LIB[i]; i += 2)
    if (!strncmp(LYRA_PY_LIB[i], path, n) && LYRA_PY_LIB[i][n] == '/') return MP_IMPORT_STAT_DIR;
  return MP_IMPORT_STAT_NO_EXIST;
}

mp_lexer_t *mp_lexer_new_from_file(qstr filename) {
  size_t len;
  const char *src = find_source(qstr_str(filename), &len);
  if (!src) mp_raise_OSError(MP_ENOENT);
  return mp_lexer_new_from_str_len(filename, src, len, 0);
}

/* ---------- mémoire ---------- */

void gc_collect(void) {
  gc_collect_start();
  gc_helper_collect_regs_and_stack();
  gc_collect_end();
}

void nlr_jump_fail(void *val) {
  (void)val;
  extern jmp_buf g_home_jmp;
  s_on = false;
  longjmp(g_home_jmp, 1);
  for (;;) {
  }
}
