#!/usr/bin/env python3
"""Lyra : génère les ressources du système (police et icônes) en C.

  python3 outils/generer_ressources.py [--apercu dossier]

- Police : Source Code Pro (c) Adobe, licence SIL Open Font License 1.1
  (voir ressources/LICENCE-SourceCodePro.md), rendue en deux tailles à chasse
  fixe : 10x18 et 7x14 pixels, 16 niveaux de gris. Les rares caractères absents
  sont pris dans DejaVu Sans Mono (ressources/LICENCE-DejaVu.txt) ;
  « ᴇ » (notation scientifique) est dessiné à partir d'un E réduit.
- Icônes : ressources/icones/*.png (56x56, dessins originaux de Lyra).
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

ICI = os.path.dirname(os.path.abspath(__file__))
RACINE = os.path.dirname(ICI)
SRC = os.path.join(RACINE, 'src')

POLICE = os.path.join(RACINE, 'ressources', 'SourceCodePro-Regular.ttf')
SECOURS = '/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf'

# (largeur, hauteur, taille en pixels, ligne de base depuis le haut)
TAILLES = {'L': (10, 18, 16, 14), 'S': (7, 14, 12, 11)}


def jeu_de_caracteres():
    cps = set(range(0x20, 0x7F)) | set(range(0xA0, 0x100))
    cps |= {0x152, 0x153, 0x178}
    cps |= set(range(0x391, 0x3AA)) - {0x3A2}
    cps |= set(range(0x3B1, 0x3CA))
    cps |= {0x3D1, 0x3D5, 0x3F5}
    cps |= {0x2022, 0x2026, 0x2032, 0x2033, 0x2070, 0x2071}
    cps |= set(range(0x2074, 0x207F + 1)) | set(range(0x2080, 0x208E + 1))
    cps |= {0x2090, 0x2093, 0x2099}
    cps |= set(range(0x2190, 0x2195)) | {0x21D0, 0x21D2, 0x21D4}
    cps |= {0x2200, 0x2202, 0x2203, 0x2205, 0x2206, 0x2207, 0x2208, 0x2209,
            0x2211, 0x2212, 0x2213, 0x2217, 0x2218, 0x221A, 0x221B, 0x221D,
            0x221E, 0x2220, 0x2227, 0x2228, 0x2229, 0x222A, 0x222B, 0x2234,
            0x2248, 0x2260, 0x2261, 0x2264, 0x2265, 0x2282, 0x2283, 0x2286,
            0x2287, 0x22C5, 0x2302, 0x2308, 0x2309, 0x230A, 0x230B}
    cps |= {0x25B2, 0x25B6, 0x25BC, 0x25C0, 0x25CF, 0x25CB, 0x2713, 0x2715}
    cps |= {0x1D07, 0x20AC, 0x2030, 0x2116, 0x2122, 0x2153, 0x2154}
    return sorted(cps)


def rendre(cp, police, secours, w, h, base):
    im = Image.new('L', (w, h), 0)
    d = ImageDraw.Draw(im)
    if cp == 0x1D07:  # petit E majuscule
        f = police[1]
        d.text((1 if w > 7 else 0, base), 'E', font=f, fill=255, anchor='ls')
        return im
    ch = chr(cp)
    f = police[0] if police[0].getmask(ch).getbbox() is not None or ch == ' ' or cp in (0xA0,) else None
    if f is None or not a_le_glyphe(police[2], cp):
        f = secours
    d.text((0, base), ch, font=f, fill=255, anchor='ls')
    return im


_cmaps = {}


def a_le_glyphe(chemin, cp):
    if chemin not in _cmaps:
        from fontTools.ttLib import TTFont
        _cmaps[chemin] = TTFont(chemin).getBestCmap()
    return cp in _cmaps[chemin]


def main():
    apercu = None
    if '--apercu' in sys.argv:
        apercu = sys.argv[sys.argv.index('--apercu') + 1]
    cps = jeu_de_caracteres()
    out = ['// Généré par outils/generer_ressources.py : ne pas modifier à la main.',
           '// Police : Source Code Pro (c) Adobe, licence SIL OFL 1.1.',
           '#include "res.h"', '']
    out.append('const uint16_t FONT_CODES[%d] = {' % len(cps))
    out.append(', '.join('0x%04X' % c for c in cps))
    out.append('};')
    out.append('const int FONT_COUNT = %d;' % len(cps))
    for k, (w, h, px, base) in TAILLES.items():
        f = ImageFont.truetype(POLICE, px)
        petit = ImageFont.truetype(POLICE, int(px * 0.78))
        sec = ImageFont.truetype(SECOURS, px)
        glyphes = [rendre(c, (f, petit, POLICE), sec, w, h, base) for c in cps]
        octets = []
        for g in glyphes:
            # contour un peu affiné : le trait paraît moins gras sur l'écran
            px4 = [int(255 * (v / 255) ** 1.45 + 0.5) >> 4 for v in g.getdata()]
            if len(px4) % 2:
                px4.append(0)
            octets += [(px4[i] << 4) | px4[i + 1] for i in range(0, len(px4), 2)]
        out.append('const uint8_t FONT_%s[%d] = {' % (k, len(octets)))
        for i in range(0, len(octets), 24):
            out.append(', '.join(str(b) for b in octets[i:i + 24]) + ',')
        out.append('};')
        # largeur réelle de chaque caractère (écriture proportionnelle) :
        # (première colonne utilisée << 4) | nombre de colonnes
        met = []
        for c, g in zip(cps, glyphes):
            bb = g.point(lambda v: 255 if v > 24 else 0).getbbox()
            if c in (0x20, 0xA0) or not bb:
                met.append(min(w // 2 - 1, 15))  # espace
            else:
                met.append((bb[0] << 4) | (bb[2] - bb[0]))
        out.append('const uint8_t FONT_%sM[%d] = {' % (k, len(met)))
        for i in range(0, len(met), 24):
            out.append(', '.join(str(b) for b in met[i:i + 24]) + ',')
        out.append('};')
        if apercu:
            cols = 32
            rows = (len(glyphes) + cols - 1) // cols
            planche = Image.new('L', (cols * (w + 1), rows * (h + 1)), 40)
            for i, g in enumerate(glyphes):
                planche.paste(g, ((i % cols) * (w + 1), (i // cols) * (h + 1)))
            planche = planche.resize((planche.width * 3, planche.height * 3), Image.NEAREST)
            planche.save(os.path.join(apercu, 'police_%s.png' % k))
    open(os.path.join(SRC, 'res_font.c'), 'w').write('\n'.join(out) + '\n')

    noms = ['calculs', 'grapheur', 'python', 'statistiques', 'probabilites', 'equations',
            'suites', 'regressions', 'elements', 'inference', 'finance', 'parametres']
    out = ['// Généré par outils/generer_ressources.py : ne pas modifier à la main.',
           '// Icônes originales de Lyra (56x56), couleur RGB565 et opacité.', '#include "res.h"', '']
    for n in noms:
        im = Image.open(os.path.join(RACINE, 'ressources', 'icones', n + '.png')).convert('RGBA')
        assert im.size == (ICON_W, ICON_W), (n, im.size)
        cols, alph = [], []
        for r, g, b, a in im.getdata():
            cols.append(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3))
            alph.append(a)
        out.append('static const uint16_t IC_%s[%d] = {' % (n, len(cols)))
        for i in range(0, len(cols), 16):
            out.append(', '.join('0x%04X' % c for c in cols[i:i + 16]) + ',')
        out.append('};')
        out.append('static const uint8_t IA_%s[%d] = {' % (n, len(alph)))
        for i in range(0, len(alph), 24):
            out.append(', '.join(str(a) for a in alph[i:i + 24]) + ',')
        out.append('};')
    out.append('const icon_t ICONS[%d] = {' % len(noms))
    out += ['  {IC_%s, IA_%s},' % (n, n) for n in noms]
    out.append('};')
    open(os.path.join(SRC, 'res_icons.c'), 'w').write('\n'.join(out) + '\n')
    print('police : %d caractères ; icônes : %d' % (len(cps), len(noms)))


ICON_W = 56

if __name__ == '__main__':
    main()
