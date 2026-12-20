// Lyra : mémoire de travail partagée. Sur la calculatrice, elle occupe la zone
// prévue par le système pour ce rôle (section .bss.$tree_stack).
#include "work.h"

#ifdef PLATFORM_DEVICE
__attribute__((section(".bss.$tree_stack"), used))
#endif
union work_u g_work;
