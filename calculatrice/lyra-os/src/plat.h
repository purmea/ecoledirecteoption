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
void plat_pull(int x, int y, int w, int h, uint16_t *pixels);  // lecture de l'écran
void plat_vblank(void);
void plat_msleep(uint32_t ms);
uint32_t plat_millis(void);
void plat_battery(int *level, bool *charging);  // niveau de 0 à 5
void plat_set_brightness(int level);            // de 1 à 10
void plat_led(int color);                       // 0 éteinte, 1 bleu, 2 violet, 3 blanc, 4 cyan

// Mémoire de stockage du système (fichiers « nom.extension », gardés pendant la veille)
int plat_load(const char *name, const char *ext, void *buf, int max);  // taille lue ou -1
bool plat_save(const char *name, const char *ext, const void *buf, int size);
const char *plat_record(const char *name, const char *ext, int *size);  // contenu ou NULL
int plat_count(const char *ext);
bool plat_name_at(const char *ext, int i, char *base, int max);
bool plat_remove(const char *name, const char *ext);
bool plat_rename(const char *old_name, const char *ext, const char *new_name);
int plat_free_space(void);
bool plat_key_down(int key);  // touche enfoncée en ce moment (numéro de touche)
// Informations : 0 version du système officiel, 1 numéro de série, 2 identifiant FCC
const char *plat_info(int which);

// Fourni par Lyra
void lyra_main(void);
void ui_refresh_screen(void);

#ifdef __cplusplus
}
#endif

#endif
