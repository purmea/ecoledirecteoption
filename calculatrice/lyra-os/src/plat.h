// Lyra : interface avec la calculatrice (écran, clavier, temps, batterie).
#ifndef LYRA_PLAT_H
#define LYRA_PLAT_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Prochain événement (numéro de touche ou événement spécial, voir keys.h).
// *timeout_ms : délai d'attente (-1 : sans limite), diminué du temps écoulé.
int plat_event(int32_t *timeout_ms);
void plat_push(int x, int y, int w, int h, const uint16_t *pixels);
void plat_vblank(void);
void plat_msleep(uint32_t ms);
uint32_t plat_millis(void);
void plat_battery(int *level, bool *charging);  // niveau de 0 à 5
void plat_set_brightness(int level);            // de 1 à 5

// Fourni par Lyra
void lyra_main(void);
void ui_refresh_screen(void);

#ifdef __cplusplus
}
#endif

#endif
