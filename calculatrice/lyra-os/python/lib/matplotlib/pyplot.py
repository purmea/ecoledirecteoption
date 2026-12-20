# Lyra : module matplotlib.pyplot (graphiques simples), écrit pour Lyra.
# Les tracés sont gardés puis dessinés par show().
from math import floor, ceil, log10, sqrt, isfinite
from kandinsky import fill_rect, draw_string, _line

_W = 320
_H = 222
_PAL = ((76, 85, 201), (232, 96, 76), (30, 122, 82), (183, 138, 0), (142, 47, 126), (0, 140, 170))
_SHORT = {'b': 'blue', 'r': 'red', 'g': 'green', 'k': 'black', 'c': 'cyan', 'm': 'magenta', 'y': 'yellow', 'w': 'white'}

class _P:
  pass

_p = _P()

def _reset():
  _p.items = []
  _p.lim = None
  _p.grid = False
  _p.axes = True
  _p.k = 0

_reset()

def _col(c):
  if c is None:
    c = _PAL[_p.k % len(_PAL)]
    _p.k += 1
    return c
  if isinstance(c, str) and c in _SHORT:
    return _SHORT[c]
  return c

def _seq(v):
  if isinstance(v, (int, float)):
    return [v]
  return list(v)

def plot(x, y=None, color=None):
  if isinstance(y, str):
    color = y[0] if y else None
    y = None
  if y is None:
    y = _seq(x)
    x = list(range(len(y)))
  x = _seq(x)
  y = _seq(y)
  if len(x) != len(y):
    raise ValueError("x et y n'ont pas la meme longueur")
  _p.items.append(('l', x, y, _col(color)))

def scatter(x, y, color=None):
  x = _seq(x)
  y = _seq(y)
  if len(x) != len(y):
    raise ValueError("x et y n'ont pas la meme longueur")
  _p.items.append(('s', x, y, _col(color)))

def bar(x, height, width=0.8, bottom=0, color=None):
  x = _seq(x)
  h = _seq(height)
  if len(h) == 1:
    h = h * len(x)
  w = _seq(width)
  if len(w) == 1:
    w = w * len(x)
  b = _seq(bottom)
  if len(b) == 1:
    b = b * len(x)
  _p.items.append(('b', x, h, _col(color), w, b))

def hist(x, bins=10, color=None):
  x = _seq(x)
  if not x:
    return
  if isinstance(bins, int):
    lo = min(x)
    hi = max(x)
    if hi == lo:
      hi = lo + 1
    edges = [lo + (hi - lo) * i / bins for i in range(bins + 1)]
  else:
    edges = sorted(bins)
  n = len(edges) - 1
  counts = [0] * n
  for v in x:
    for i in range(n):
      if edges[i] <= v < edges[i + 1] or (i == n - 1 and v == edges[n]):
        counts[i] += 1
        break
  mids = [(edges[i] + edges[i + 1]) / 2 for i in range(n)]
  ws = [edges[i + 1] - edges[i] for i in range(n)]
  _p.items.append(('b', mids, counts, _col(color), ws, [0] * n))
  return counts, edges

def text(x, y, s):
  _p.items.append(('t', [x], [y], str(s)))

def arrow(x, y, dx, dy, head_width=0.003, color=None):
  _p.items.append(('a', [x, x + dx], [y, y + dy], _col(color), head_width))

def grid(on=None):
  _p.grid = (not _p.grid) if on is None else bool(on)

def axis(*a):
  if not a:
    return _limits()
  v = a[0]
  if v == 'off' or v is False:
    _p.axes = False
  elif v == 'on' or v is True:
    _p.axes = True
  elif v == 'auto':
    _p.lim = None
  else:
    v = list(v)
    if len(v) != 4:
      raise ValueError("axis attend [xmin, xmax, ymin, ymax]")
    _p.lim = [float(t) for t in v]
  return _limits()

def _limits():
  if _p.lim:
    return tuple(_p.lim)
  xs = []
  ys = []
  for it in _p.items:
    if it[0] == 'b':
      for i in range(len(it[1])):
        xs.append(it[1][i] - it[4][i] / 2)
        xs.append(it[1][i] + it[4][i] / 2)
        ys.append(it[5][i])
        ys.append(it[5][i] + it[2][i])
    else:
      xs += it[1]
      ys += it[2]
  xs = [v for v in xs if isfinite(v)]
  ys = [v for v in ys if isfinite(v)]
  if not xs:
    return (-1.0, 1.0, -1.0, 1.0)
  def fit(lo, hi):
    if hi - lo < 1e-12 * (abs(lo) + abs(hi) + 1e-300):
      d = abs(lo) / 2 if lo else 1
      return lo - d, hi + d
    m = (hi - lo) * 0.05
    return lo - m, hi + m
  a, b = fit(min(xs), max(xs))
  c, d = fit(min(ys), max(ys))
  return (a, b, c, d)

def _step(r, n):
  raw = r / n
  m = 10 ** floor(log10(raw))
  q = raw / m
  return (1 if q < 1.5 else 2 if q < 3 else 5 if q < 7 else 10) * m

def _fmt(v, st):
  if abs(v) < st / 1e6:
    v = 0
  if st >= 1 and abs(v) < 1e6:
    return str(int(round(v)))
  s = '%.4g' % v
  return s

def show():
  x0, x1, y0, y1 = _limits()
  if x1 <= x0 or y1 <= y0:
    raise ValueError("axes incorrects")
  sx = (_W - 1) / (x1 - x0)
  sy = (_H - 1) / (y1 - y0)
  def X(v):
    return int(round((v - x0) * sx))
  def Y(v):
    return int(round((y1 - v) * sy))
  fill_rect(0, 0, _W, _H, (255, 255, 255))
  gx = _step(x1 - x0, 6)
  gy = _step(y1 - y0, 5)
  if _p.grid:
    t = ceil(x0 / gx) * gx
    while t <= x1:
      fill_rect(X(t), 0, 1, _H, (233, 237, 241))
      t += gx
    t = ceil(y0 / gy) * gy
    while t <= y1:
      fill_rect(0, Y(t), _W, 1, (233, 237, 241))
      t += gy
  if _p.axes:
    ax = min(max(Y(0), 0), _H - 1)
    ay = min(max(X(0), 0), _W - 1)
    k = (106, 118, 132)
    fill_rect(0, ax, _W, 1, k)
    fill_rect(ay, 0, 1, _H, k)
    t = ceil(x0 / gx) * gx
    while t <= x1:
      px = X(t)
      fill_rect(px, ax - 2, 1, 5, k)
      if abs(t) > gx / 2:
        s = _fmt(t, gx)
        ty = ax + 4 if ax < _H - 18 else ax - 17
        draw_string(s, min(max(px - 3 * len(s), 0), _W - 7 * len(s)), ty, k, (255, 255, 255), True)
      t += gx
    t = ceil(y0 / gy) * gy
    while t <= y1:
      py = Y(t)
      fill_rect(ay - 2, py, 5, 1, k)
      if abs(t) > gy / 2:
        s = _fmt(t, gy)
        tx = ay + 5 if ay < _W - 50 else ay - 5 - 7 * len(s)
        draw_string(s, tx, min(max(py - 7, 0), _H - 14), k, (255, 255, 255), True)
      t += gy
  for it in _p.items:
    kind = it[0]
    xs = it[1]
    ys = it[2]
    if kind == 'l':
      for i in range(1, len(xs)):
        a = (xs[i - 1], ys[i - 1])
        b = (xs[i], ys[i])
        if isfinite(a[1]) and isfinite(b[1]):
          _line(X(a[0]), Y(a[1]), X(b[0]), Y(b[1]), it[3], 2)
      if len(xs) == 1:
        fill_rect(X(xs[0]) - 1, Y(ys[0]) - 1, 3, 3, it[3])
    elif kind == 's':
      for i in range(len(xs)):
        px = X(xs[i])
        py = Y(ys[i])
        fill_rect(px - 2, py - 1, 5, 3, it[3])
        fill_rect(px - 1, py - 2, 3, 5, it[3])
    elif kind == 'b':
      for i in range(len(xs)):
        l = X(xs[i] - it[4][i] / 2)
        r = X(xs[i] + it[4][i] / 2)
        a = Y(it[5][i])
        b = Y(it[5][i] + ys[i])
        top = min(a, b)
        fill_rect(l, top, max(r - l, 1), max(abs(a - b), 1), it[3])
    elif kind == 't':
      draw_string(it[3], X(xs[0]), Y(ys[0]) - 14, (27, 35, 44), (255, 255, 255), True)
    elif kind == 'a':
      ax0 = X(xs[0])
      ay0 = Y(ys[0])
      ax1 = X(xs[1])
      ay1 = Y(ys[1])
      _line(ax0, ay0, ax1, ay1, it[3], 2)
      dx = ax1 - ax0
      dy = ay1 - ay0
      n = sqrt(dx * dx + dy * dy)
      if n > 0:
        ux = dx / n
        uy = dy / n
        h = 7
        for s in (-1, 1):
          bx = ax1 - h * ux + s * h * 0.6 * uy
          by = ay1 - h * uy - s * h * 0.6 * ux
          _line(ax1, ay1, int(bx), int(by), it[3], 2)
  _reset()
