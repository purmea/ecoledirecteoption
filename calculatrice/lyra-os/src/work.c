// Lyra : mémoire partagée. Sur la calculatrice, la mémoire de travail occupe la
// zone prévue par le système pour ce rôle (section .bss.$tree_stack).
#include "compat.h"
#include "work.h"

#include <string.h>

#include "expr.h"
#include "plat.h"

#ifdef PLATFORM_DEVICE
__attribute__((section(".bss.$tree_stack"), used))
#endif
union work_u g_work;

union app_u g_app;

static const char *s_name = NULL;
void (*g_leave_hook)(void) = NULL;
static int s_size = 0;

bool app_load(const char *name, int size) {
  app_leave();
  s_name = name;
  s_size = size;
  if (plat_load(name, "lyr", g_app.c, size) == size) return true;
  memset(g_app.c, 0, size);
  return false;
}

void app_leave(void) {
  if (g_leave_hook) {
    void (*h)(void) = g_leave_hook;
    g_leave_hook = NULL;
    h();
  }
  if (s_name) plat_save(s_name, "lyr", g_app.c, s_size);
  s_name = NULL;
  g_expr_seq = false;  // mode « suites » de l'analyseur
  g_seq_eval = NULL;
}
