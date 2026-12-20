// Lyra : couche d'adaptation de MicroPython (déclarations pour le cœur).
#ifndef LYRA_MPHAL_H
#define LYRA_MPHAL_H

struct _vstr_t;
// Saisie d'une ligne pour input() (voir lyra_port.c)
int lyra_py_readline(struct _vstr_t *line, const char *prompt);
#define mp_hal_readline lyra_py_readline
void mp_hal_set_interrupt_char(int c);  // sans effet : la touche retour interrompt
#define mp_hal_pin_obj_t  // pas de broches : évite extmod/virtpin.h

#endif
