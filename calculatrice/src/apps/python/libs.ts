// Code Python embarqué : prélude d'exécution et modules graphiques.

export const PRELUDE = `
import builtins
class _LyraNeedInput(Exception):
    pass
_lyra_q = []
def _lyra_setup(seed, inputs):
    global _lyra_q
    import json
    _lyra_q = json.loads(inputs)
    if seed is not None:
        try:
            import random
            random.seed(seed)
        except Exception:
            pass
def _lyra_input(prompt=''):
    p = str(prompt)
    if _lyra_q:
        v = _lyra_q.pop(0)
        print(p + v)
        return v
    print(p, end='')
    raise _LyraNeedInput()
builtins.input = _lyra_input
def _lyra_exec(src, name):
    exec(compile(src, name, 'exec'), globals())
def _lyra_single(src):
    try:
        c = compile(src, '<console>', 'eval')
    except SyntaxError:
        exec(compile(src, '<console>', 'exec'), globals())
        return
    r = eval(c, globals())
    if r is not None:
        print(repr(r))
`

const COLORS = `
_NOMS = {
    'black': (0, 0, 0), 'noir': (0, 0, 0), 'white': (255, 255, 255), 'blanc': (255, 255, 255),
    'red': (220, 50, 47), 'rouge': (220, 50, 47), 'green': (46, 160, 67), 'vert': (46, 160, 67),
    'blue': (40, 90, 210), 'bleu': (40, 90, 210), 'yellow': (240, 200, 20), 'jaune': (240, 200, 20),
    'orange': (245, 130, 32), 'purple': (140, 60, 180), 'violet': (140, 60, 180),
    'pink': (240, 110, 170), 'rose': (240, 110, 170), 'brown': (140, 85, 40), 'marron': (140, 85, 40),
    'grey': (128, 128, 128), 'gray': (128, 128, 128), 'gris': (128, 128, 128),
    'cyan': (0, 180, 200), 'magenta': (200, 40, 160), 'teal': (13, 124, 114),
    'b': (40, 90, 210), 'r': (220, 50, 47), 'g': (46, 160, 67), 'k': (0, 0, 0), 'y': (240, 200, 20), 'c': (0, 180, 200), 'm': (200, 40, 160), 'w': (255, 255, 255),
}
def _couleur(c):
    if isinstance(c, str):
        s = c.strip().lower()
        if s.startswith('#') and len(s) == 7:
            return s
        if s in _NOMS:
            c = _NOMS[s]
        else:
            raise ValueError('couleur inconnue : ' + c)
    if isinstance(c, (tuple, list)) and len(c) == 3:
        if all(isinstance(v, float) for v in c) and all(0 <= v <= 1 for v in c):
            c = [int(v * 255) for v in c]
        r, g, b = [max(0, min(255, int(v))) for v in c]
        return '#%02x%02x%02x' % (r, g, b)
    if isinstance(c, int):
        return '#%06x' % (c & 0xffffff)
    raise TypeError('couleur invalide')
`

const ECRAN = `# Dessin point par point sur l'écran (320 x 222)
import _lyra
LARGEUR = 320
HAUTEUR = 222
${COLORS}
def effacer(couleur=(255, 255, 255)):
    _lyra.draw('clear', _couleur(couleur))
def pixel(x, y, couleur=(0, 0, 0)):
    _lyra.draw('pixel', int(x), int(y), _couleur(couleur))
def rectangle(x, y, largeur, hauteur, couleur=(0, 0, 0)):
    _lyra.draw('rect', int(x), int(y), int(largeur), int(hauteur), _couleur(couleur))
def ligne(x1, y1, x2, y2, couleur=(0, 0, 0), epaisseur=1):
    _lyra.draw('line', x1, y1, x2, y2, _couleur(couleur), epaisseur)
def cercle(x, y, rayon, couleur=(0, 0, 0), plein=False):
    _lyra.draw('circle', x, y, rayon, _couleur(couleur), bool(plein))
def texte(chaine, x, y, couleur=(0, 0, 0), fond=None):
    _lyra.draw('text', str(chaine), int(x), int(y), _couleur(couleur), _couleur(fond) if fond is not None else '')
def couleur(r, g, b):
    return (r, g, b)
def actualiser():
    _lyra.flush()
`

const TURTLE = `# Tortue graphique
import _lyra, math, time
${COLORS}
_x = 0.0
_y = 0.0
_cap = 0.0
_stylo = True
_couleur_t = '#000000'
_epaisseur = 1
_vitesse = 0
_cache = False
def _ecran(x, y):
    return 160 + x, 111 - y
def _pause():
    if 0 < _vitesse < 10:
        time.sleep_ms((10 - _vitesse) * 4)
        _lyra.flush()
def _vers(nx, ny):
    global _x, _y
    if _stylo:
        a = _ecran(_x, _y)
        b = _ecran(nx, ny)
        _lyra.draw('line', a[0], a[1], b[0], b[1], _couleur_t, _epaisseur)
    _x, _y = nx, ny
    _pause()
def forward(d):
    r = math.radians(_cap)
    _vers(_x + d * math.cos(r), _y + d * math.sin(r))
def backward(d):
    forward(-d)
def left(a):
    global _cap
    _cap = (_cap + a) % 360
def right(a):
    left(-a)
def goto(x, y=None):
    if y is None:
        x, y = x
    _vers(float(x), float(y))
def setheading(a):
    global _cap
    _cap = a % 360
def heading():
    return _cap
def position():
    return (_x, _y)
def xcor():
    return _x
def ycor():
    return _y
def home():
    goto(0, 0)
    setheading(0)
def penup():
    global _stylo
    _stylo = False
def pendown():
    global _stylo
    _stylo = True
def isdown():
    return _stylo
def color(*c):
    global _couleur_t
    if len(c) == 1:
        c = c[0]
    _couleur_t = _couleur(c)
def pencolor(*c):
    color(*c)
def pensize(e=None):
    global _epaisseur
    if e is None:
        return _epaisseur
    _epaisseur = max(1, e)
def speed(v=None):
    global _vitesse
    if v is None:
        return _vitesse
    _vitesse = int(v)
def circle(rayon, angle=360, steps=None):
    n = steps or max(12, int(abs(angle) / 6))
    pas = 2 * math.pi * abs(rayon) * abs(angle) / 360 / n
    da = angle / n * (1 if rayon >= 0 else -1)
    for i in range(n):
        left(da / 2)
        forward(pas)
        left(da / 2)
def dot(taille=5, c=None):
    p = _ecran(_x, _y)
    _lyra.draw('circle', p[0], p[1], taille / 2, _couleur(c) if c is not None else _couleur_t, True)
def write(s, *args, **kw):
    p = _ecran(_x, _y)
    _lyra.draw('text', str(s), int(p[0]), int(p[1]) - 12, _couleur_t, '')
def reset():
    global _x, _y, _cap, _stylo, _couleur_t, _epaisseur
    _x = _y = _cap = 0.0
    _stylo = True
    _couleur_t = '#000000'
    _epaisseur = 1
    _lyra.draw('clear', '#ffffff')
def clear():
    _lyra.draw('clear', '#ffffff')
def hideturtle():
    pass
def showturtle():
    pass
def done():
    _lyra.flush()
fd = forward
bk = back = backward
lt = left
rt = right
pu = up = penup
pd = down = pendown
pos = position
setpos = setposition = goto
seth = setheading
width = pensize
ht = hideturtle
st = showturtle
_lyra.draw('clear', '#ffffff')
`

const PYPLOT = `# Tracé de graphiques (sous-ensemble de matplotlib.pyplot)
import _lyra, math
${COLORS}
_PALETTE = ['#e8604c', '#4c55c9', '#0d9c8c', '#d9930f', '#9c3fb5', '#2f7fd6']
_series = []
_textes = []
_fleches = []
_fenetre = None
_grille = False
_axes = True
def _suivante():
    return _PALETTE[len(_series) % len(_PALETTE)]
def plot(x, y=None, color=None, *args, **kw):
    if y is None:
        y = list(x)
        x = list(range(len(y)))
    if isinstance(x, (int, float)):
        x, y = [x], [y]
    c = kw.get('c', color)
    _series.append(('line', list(x), list(y), _couleur(c) if c else _suivante()))
def scatter(x, y, color=None, **kw):
    c = kw.get('c', color)
    if isinstance(x, (int, float)):
        x, y = [x], [y]
    _series.append(('scatter', list(x), list(y), _couleur(c) if c else _suivante()))
def bar(x, hauteur, width=0.8, bottom=0, color=None, **kw):
    if isinstance(x, (int, float)):
        x, hauteur = [x], [hauteur]
    if isinstance(hauteur, (int, float)):
        hauteur = [hauteur] * len(x)
    _series.append(('bar', list(x), list(hauteur), _couleur(color) if color else _suivante(), width, bottom))
def hist(donnees, bins=10, color=None, **kw):
    d = sorted(donnees)
    if not d:
        return
    if isinstance(bins, int):
        a, b = d[0], d[-1]
        if a == b:
            b = a + 1
        bornes = [a + (b - a) * i / bins for i in range(bins + 1)]
    else:
        bornes = list(bins)
    eff = [0] * (len(bornes) - 1)
    for v in d:
        for i in range(len(eff)):
            if bornes[i] <= v < bornes[i + 1] or (i == len(eff) - 1 and v == bornes[-1]):
                eff[i] += 1
                break
    centres = [(bornes[i] + bornes[i + 1]) / 2 for i in range(len(eff))]
    larg = [bornes[i + 1] - bornes[i] for i in range(len(eff))]
    _series.append(('hist', centres, eff, _couleur(color) if color else _suivante(), larg, 0))
def text(x, y, s):
    _textes.append((x, y, str(s)))
def arrow(x, y, dx, dy, **kw):
    _fleches.append((x, y, dx, dy))
def axis(v=None):
    global _fenetre, _axes
    if v is None:
        return _fenetre
    if v == 'off':
        _axes = False
    elif v == 'on':
        _axes = True
    elif v in ('auto', 'equal'):
        _fenetre = None
    else:
        _fenetre = tuple(v)
    return _fenetre
def grid(b=None):
    global _grille
    _grille = (not _grille) if b is None else bool(b)
def _pas(etendue, px):
    brut = etendue / max(1, px / 40)
    p = 10 ** math.floor(math.log10(brut)) if brut > 0 else 1
    for m in (1, 2, 5, 10):
        if m * p >= brut:
            return m * p
    return 10 * p
def show():
    global _series, _textes, _fleches, _fenetre, _grille
    W, H = 320, 222
    xs, ys = [], []
    for s in _series:
        xs += s[1]
        ys += s[2]
        if s[0] in ('bar', 'hist'):
            w = s[4] if isinstance(s[4], list) else [s[4]] * len(s[1])
            xs += [s[1][i] - w[i] / 2 for i in range(len(s[1]))] + [s[1][i] + w[i] / 2 for i in range(len(s[1]))]
            ys.append(s[5])
    for t in _textes:
        xs.append(t[0]); ys.append(t[1])
    for f in _fleches:
        xs += [f[0], f[0] + f[2]]; ys += [f[1], f[1] + f[3]]
    if _fenetre:
        x0, x1, y0, y1 = _fenetre
    elif xs:
        x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
        if x0 == x1: x0 -= 1; x1 += 1
        if y0 == y1: y0 -= 1; y1 += 1
        dx, dy = (x1 - x0) * 0.08, (y1 - y0) * 0.1
        x0 -= dx; x1 += dx; y0 -= dy; y1 += dy
    else:
        x0, x1, y0, y1 = 0, 1, 0, 1
    X = lambda x: (x - x0) / (x1 - x0) * W
    Y = lambda y: H - (y - y0) / (y1 - y0) * H
    _lyra.draw('clear', '#ffffff')
    if _axes:
        px, py = _pas(x1 - x0, W), _pas(y1 - y0, H)
        if _grille:
            g = math.ceil(x0 / px) * px
            while g <= x1:
                _lyra.draw('line', X(g), 0, X(g), H, '#e4e8ec', 1); g += px
            g = math.ceil(y0 / py) * py
            while g <= y1:
                _lyra.draw('line', 0, Y(g), W, Y(g), '#e4e8ec', 1); g += py
        ax = min(max(Y(0), 0), H - 1)
        ay = min(max(X(0), 0), W - 1)
        _lyra.draw('line', 0, ax, W, ax, '#3f4a57', 1)
        _lyra.draw('line', ay, 0, ay, H, '#3f4a57', 1)
        g = math.ceil(x0 / px) * px
        while g <= x1:
            if abs(g) > px / 2:
                _lyra.draw('line', X(g), ax - 2, X(g), ax + 2, '#3f4a57', 1)
                _lyra.draw('label', ('%g' % round(g, 10)), X(g), min(ax + 4, H - 10), '#3f4a57', 'top')
            g += px
        g = math.ceil(y0 / py) * py
        while g <= y1:
            if abs(g) > py / 2:
                _lyra.draw('line', ay - 2, Y(g), ay + 2, Y(g), '#3f4a57', 1)
                _lyra.draw('label', ('%g' % round(g, 10)), ay + 4, Y(g), '#3f4a57', 'left')
            g += py
    for s in _series:
        k, sx, sy, c = s[0], s[1], s[2], s[3]
        if k == 'line':
            for i in range(len(sx) - 1):
                _lyra.draw('line', X(sx[i]), Y(sy[i]), X(sx[i + 1]), Y(sy[i + 1]), c, 1.6)
            if len(sx) == 1:
                _lyra.draw('circle', X(sx[0]), Y(sy[0]), 2, c, True)
        elif k == 'scatter':
            for i in range(len(sx)):
                _lyra.draw('circle', X(sx[i]), Y(sy[i]), 2.5, c, True)
        else:
            w = s[4] if isinstance(s[4], list) else [s[4]] * len(sx)
            for i in range(len(sx)):
                a, b = X(sx[i] - w[i] / 2), X(sx[i] + w[i] / 2)
                t, bas = Y(sy[i] + s[5]), Y(s[5])
                _lyra.draw('rect', a, min(t, bas), max(1, b - a - (1 if k == 'hist' else 0)), abs(bas - t), c)
    for f in _fleches:
        _lyra.draw('arrow', X(f[0]), Y(f[1]), X(f[0] + f[2]), Y(f[1] + f[3]), '#1b232c')
    for t in _textes:
        _lyra.draw('text', t[2], X(t[0]), Y(t[1]) - 12, '#1b232c', '')
    _lyra.flush()
    _series, _textes, _fleches, _fenetre, _grille = [], [], [], None, False
`

export const LIBS: Record<string, string> = {
  'ecran.py': ECRAN,
  'turtle.py': TURTLE,
  'matplotlib/__init__.py': '',
  'matplotlib/pyplot.py': PYPLOT,
}
