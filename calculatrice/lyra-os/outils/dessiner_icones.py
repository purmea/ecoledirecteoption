#!/usr/bin/env python3
"""Lyra : dessine les icônes des applications (ressources/icones/*.png, 56x56).

  python3 outils/dessiner_icones.py [--apercu fichier.png]

Dessins originaux de Lyra, tracés ici en formes simples (rendu 8x puis réduit).
Le logo Python (deux serpents) est la marque du langage Python, utilisée pour
désigner l'application Python ; ses couleurs sont celles de la Python Software
Foundation.
"""
import math
import os
import sys

from PIL import Image, ImageDraw

ICI = os.path.dirname(os.path.abspath(__file__))
SORTIE = os.path.join(os.path.dirname(ICI), 'ressources', 'icones')

T = 56          # taille finale
K = 8           # suréchantillonnage
S = T * K       # taille de travail
RAYON = 11 * K  # coins de l'icône

# Couleurs : palette de l'interface (gris neutres et jaune des barres d'état)
JAUNE = (255, 183, 52)
JAUNE_C = (255, 214, 140)
JAUNE_F = (222, 146, 18)
ARDOISE = (51, 51, 51)
ARDOISE_2 = (167, 167, 167)
BLEU = (80, 117, 242)
BLEU_C = (96, 193, 236)
ROUGE = (255, 0, 12)
ORANGE = (254, 135, 31)
VERT = (80, 193, 2)
MAGENTA = (255, 5, 136)
CLAIR = (236, 236, 236)
CLAIR_2 = (217, 217, 217)
BLANC = (255, 255, 255)
ENCRE = (51, 51, 51)


def u(v):
    """Coordonnée en points de l'icône finale (0 à 56) vers la zone de travail."""
    return int(round(v * K))


def fond(couleur, bas=None, hauteur_bas=0):
    """Fond carré ; les coins sont arrondis à la fin (voir fin)."""
    im = Image.new('RGBA', (S, S), couleur + (255,))
    d = ImageDraw.Draw(im)
    if bas:
        d.rectangle((0, S - u(hauteur_bas), S, S), fill=bas + (255,))
    return im, d


def fin(im):
    masque = Image.new('L', (S, S), 0)
    ImageDraw.Draw(masque).rounded_rectangle((0, 0, S - 1, S - 1), RAYON, fill=255)
    im.putalpha(masque)
    return im.resize((T, T), Image.LANCZOS)


def trait(d, pts, couleur, largeur):
    pts = [(u(x), u(y)) for x, y in pts]
    d.line(pts, fill=couleur, width=u(largeur), joint='curve')
    r = u(largeur) / 2
    for x, y in (pts[0], pts[-1]):
        d.ellipse((x - r, y - r, x + r, y + r), fill=couleur)


def disque(d, cx, cy, r, couleur):
    d.ellipse((u(cx - r), u(cy - r), u(cx + r), u(cy + r)), fill=couleur)


def rect(d, x0, y0, x1, y1, couleur, r=0):
    if r:
        d.rounded_rectangle((u(x0), u(y0), u(x1), u(y1)), u(r), fill=couleur)
    else:
        d.rectangle((u(x0), u(y0), u(x1), u(y1)), fill=couleur)


# ---------- les douze icônes ----------

def calculs():
    im, d = fond(CLAIR)
    # quatre cases : + − × et = (case jaune)
    m = 28
    rect(d, m, m, 56, 56, JAUNE)
    rect(d, m - 0.75, 7, m + 0.75, 49, CLAIR_2)
    rect(d, 7, m - 0.75, 49, m + 0.75, CLAIR_2)
    # +
    rect(d, 9, 13, 19, 15, ARDOISE)
    rect(d, 13, 9, 15, 19, ARDOISE)
    # −
    rect(d, 37, 13, 47, 15, ARDOISE)
    # ×
    trait(d, [(10, 37), (18, 45)], ARDOISE, 2)
    trait(d, [(18, 37), (10, 45)], ARDOISE, 2)
    # =
    rect(d, 36, 37, 48, 39, BLANC)
    rect(d, 36, 42.5, 48, 44.5, BLANC)
    return fin(im)


def grapheur():
    im, d = fond(CLAIR, CLAIR_2, 14)
    # aire sous une courbe croissante et concave
    pts = [(11, 46)]
    for i in range(41):
        x = 11 + i * 0.85
        pts.append((x, 46 - 33 * math.sqrt(i / 40)))
    pts.append((45.5, 46))
    d.polygon([(u(x), u(y)) for x, y in pts], fill=JAUNE)
    trait(d, [(9, 8), (9, 47.5), (48, 47.5)], ARDOISE, 1.6)
    return fin(im)


def python():
    im, d = fond(CLAIR)
    bleu, jaune = (55, 118, 171), (255, 212, 59)  # bleu #3776AB, jaune #FFD43B
    # logo Python dans une grille de 110 unités, centré
    o, k = 8, 40 / 110

    def rr(c, x0, y0, x1, y1, r=10):
        d.rounded_rectangle((u(o + x0 * k), u(o + y0 * k), u(o + x1 * k), u(o + y1 * k)),
                            u(r * k), fill=c)

    # serpent bleu : tête en haut, corps à gauche, bande au milieu
    rr(bleu, 27, 0, 80, 40)
    rr(bleu, 0, 27, 78, 53)
    rr(bleu, 0, 27, 28, 82)
    rr(bleu, 27, 20, 80, 53, 6)
    # serpent jaune : le même tourné d'un demi-tour
    rr(jaune, 30, 70, 83, 110)
    rr(jaune, 32, 57, 110, 83)
    rr(jaune, 82, 28, 110, 83)
    rr(jaune, 30, 57, 83, 90, 6)
    disque(d, o + 38 * k, o + 11 * k, 4.2 * k, BLANC)
    disque(d, o + 72 * k, o + 99 * k, 4.2 * k, BLANC)
    return fin(im)


def statistiques():
    im, d = fond(CLAIR_2)
    # trois barres de couleurs différentes, chacune avec un triangle plus sombre
    for (x0, h), c, f in zip(((8, 16), (21.5, 30), (35, 21)),
                             (BLEU, ORANGE, VERT),
                             ((40, 74, 190), (205, 98, 10), (52, 140, 0))):
        rect(d, x0, 46 - h, x0 + 13, 46, c)
        d.polygon([(u(x0 + 13), u(46 - h)), (u(x0 + 13), u(46)), (u(x0), u(46))], fill=f)
    rect(d, 6, 46, 50, 47.6, ARDOISE)
    return fin(im)


def cloche(x, mu, sigma):
    return math.exp(-((x - mu) ** 2) / (2 * sigma ** 2))


def probabilites():
    im, d = fond(ARDOISE)
    base, haut = 45, 33
    gauche = [(8, base)] + [(x / 2, base - haut * cloche(x / 2, 27, 7)) for x in range(16, 55)] + [(27, base)]
    droite = [(27, base)] + [(x / 2, base - haut * cloche(x / 2, 27, 7)) for x in range(54, 97)] + [(48, base)]
    d.polygon([(u(x), u(y)) for x, y in gauche], fill=JAUNE)
    d.polygon([(u(x), u(y)) for x, y in droite], fill=BLEU)
    return fin(im)


def equations():
    im, d = fond(ARDOISE)
    cx, cy, r = 24, 23, 14
    d.ellipse((u(cx - r), u(cy - r), u(cx + r), u(cy + r)), outline=JAUNE, width=u(3.2))
    trait(d, [(34.5, 33.5), (46, 45)], JAUNE, 4.2)
    # x=
    trait(d, [(14.5, 18.5), (20.5, 27.5)], BLANC, 2.2)
    trait(d, [(20.5, 18.5), (14.5, 27.5)], BLANC, 2.2)
    rect(d, 24.5, 19.8, 32, 21.8, BLANC)
    rect(d, 24.5, 24.4, 32, 26.4, BLANC)
    return fin(im)


def suites():
    im, d = fond(CLAIR, CLAIR_2, 14)
    pts = [(11, 46)]
    for i, x in enumerate((11, 18, 25, 32, 39)):
        y = 39 - i * 6.5
        pts += [(x, y), (x + 7, y)]
    pts += [(46, 46)]
    d.polygon([(u(x), u(yy)) for x, yy in pts], fill=JAUNE)
    trait(d, [(9, 8), (9, 47.5), (48, 47.5)], ARDOISE, 1.6)
    return fin(im)


def regressions():
    im, d = fond(CLAIR, CLAIR_2, 14)
    trait(d, [(9, 8), (9, 47.5), (48, 47.5)], ARDOISE, 1.6)
    trait(d, [(15, 42), (45, 11)], ARDOISE, 1.6)
    for x, y in ((19, 27), (41, 21), (32, 38)):
        disque(d, x, y, 3.6, JAUNE)
    return fin(im)


def elements():
    im, d = fond(ARDOISE)
    cx, cy = 28, 28
    couche = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    for ang in (0, 60, 120):
        e = Image.new('RGBA', (S, S), (0, 0, 0, 0))
        ImageDraw.Draw(e).ellipse((u(cx - 21), u(cy - 8), u(cx + 21), u(cy + 8)),
                                  outline=BLANC, width=u(1.8))
        couche = Image.alpha_composite(couche, e.rotate(ang, resample=Image.BICUBIC, center=(u(cx), u(cy))))
    im = Image.alpha_composite(im, couche)
    d = ImageDraw.Draw(im)
    disque(d, cx, cy, 4.2, ROUGE)
    for ang, col in ((0, BLEU_C), (60, VERT), (120, JAUNE)):
        a = math.radians(ang)
        # un électron sur chaque orbite
        ex, ey = 21 * math.cos(0.9), 8 * math.sin(0.9)
        x = cx + ex * math.cos(a) + ey * math.sin(a)
        y = cy - ex * math.sin(a) + ey * math.cos(a)
        disque(d, x, y, 2.6, col)
    return fin(im)


def inference():
    im, d = fond(CLAIR)
    base, haut = 45, 32
    b = [(x / 2, base - haut * cloche(x / 2, 31, 6)) for x in range(14, 101)]
    d.polygon([(u(x), u(y)) for x, y in [(7, base)] + b + [(50, base)]], fill=BLEU_C)
    d.line([(u(x), u(y)) for x, y in b], fill=ARDOISE, width=u(1.6), joint='curve')
    a = [(x / 2, base - haut * cloche(x / 2, 22, 6)) for x in range(10, 96)]
    d.line([(u(x), u(y)) for x, y in a], fill=JAUNE, width=u(2.2), joint='curve')
    rect(d, 6, base, 50, base + 1.4, ARDOISE)
    return fin(im)


def finance():
    im, d = fond(ARDOISE)
    def piece(cx, cy, r):
        d.ellipse((u(cx - r), u(cy - r), u(cx + r), u(cy + r)), fill=JAUNE)
        d.ellipse((u(cx - r * 0.72), u(cy - r * 0.72), u(cx + r * 0.72), u(cy + r * 0.72)),
                  outline=JAUNE_F, width=u(1.2))
    # pile de pièces vues de profil
    for i in range(6):
        y = 40 - i * 4.6
        d.rounded_rectangle((u(25), u(y - 3.2), u(47), u(y + 3.2)), u(3.2), fill=JAUNE)
        rect(d, 26.5, y + 0.6, 45.5, y + 1.6, JAUNE_F)
    d.ellipse((u(25), u(13 - 3.6), u(47), u(13 + 3.6)), fill=JAUNE_C)
    piece(18.5, 37.5, 10)
    return fin(im)


def parametres():
    im, d = fond(CLAIR)
    for y, x in ((15, 19), (28, 37), (41, 25)):
        rect(d, 9, y - 1.2, 47, y + 1.2, ARDOISE_2)
        rect(d, 9, y - 1.2, x, y + 1.2, ARDOISE)
        disque(d, x, y, 5, JAUNE)
    return fin(im)


ICONES = [
    ('calculs', calculs), ('grapheur', grapheur), ('python', python),
    ('statistiques', statistiques), ('probabilites', probabilites), ('inference', inference),
    ('equations', equations), ('suites', suites), ('regressions', regressions),
    ('elements', elements), ('finance', finance), ('parametres', parametres),
]


def main():
    os.makedirs(SORTIE, exist_ok=True)
    images = []
    for nom, f in ICONES:
        im = f()
        im.save(os.path.join(SORTIE, nom + '.png'))
        images.append(im)
    if '--apercu' in sys.argv:
        planche = Image.new('RGBA', (len(images) * (T + 8) + 8, T + 16), (255, 255, 255, 255))
        for i, im in enumerate(images):
            planche.alpha_composite(im, (8 + i * (T + 8), 8))
        planche.save(sys.argv[sys.argv.index('--apercu') + 1])


if __name__ == '__main__':
    main()
