// Lyra : ressources générées (police et icônes), voir outils/generer_ressources.py.
#ifndef LYRA_RES_H
#define LYRA_RES_H

#include <stdint.h>

extern const uint16_t FONT_CODES[];
extern const int FONT_COUNT;
extern const uint8_t FONT_L[];  // 10x18, 4 bits par pixel
extern const uint8_t FONT_S[];  // 7x14, 4 bits par pixel

#define ICON_W 44
typedef struct {
  const uint16_t *color;
  const uint8_t *alpha;
} icon_t;
extern const icon_t ICONS[12];

#endif
