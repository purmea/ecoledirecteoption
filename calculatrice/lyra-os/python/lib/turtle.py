# Lyra : module turtle (tortue graphique), écrit pour Lyra.
# Repère : origine au centre de l'écran, y vers le haut, angles en degrés.
from math import sin, cos, atan2, sqrt, radians, degrees
from kandinsky import fill_rect, draw_string, color as _kc, _line, _grab, _put
from time import sleep

_W = 320
_H = 222
_S = 11  # taille de la zone sous la tortue

class _T:
  pass

_t = _T()

def _init():
  _t.x = 0.0
  _t.y = 0.0
  _t.a = 0.0
  _t.down = True
  _t.col = (0, 0, 0)
  _t.size = 1
  _t.speed = 6
  _t.show = True
  _t.under = None
  _t.ux = 0
  _t.uy = 0
  _t.mode = 255
  _t.drawn = False

_init()

def _px(x, y):
  return int(round(_W // 2 + x)), int(round(_H // 2 - y))

def _hide_sprite():
  if _t.under is not None:
    _put(_t.ux, _t.uy, _S, _S, _t.under)
    _t.under = None

def _show_sprite():
  if not _t.show:
    return
  cx, cy = _px(_t.x, _t.y)
  ux = min(max(cx - _S // 2, 0), _W - _S)
  uy = min(max(cy - _S // 2, 0), _H - _S)
  _t.under = _grab(ux, uy, _S, _S)
  _t.ux = ux
  _t.uy = uy
  r = radians(_t.a)
  tx = cx + 5 * cos(r)
  ty = cy - 5 * sin(r)
  for k in (-1, 1):
    b = r + k * 2.5
    bx = cx + 4 * cos(b)
    by = cy - 4 * sin(b)
    for i in range(5):
      f = i / 4
      _line(int(tx), int(ty), int(bx + (cx - bx) * f), int(by + (cy - by) * f), _t.col)
  _line(cx, cy, cx, cy, (245, 184, 11), 2)

def _start():
  if not _t.drawn:
    _t.drawn = True
    fill_rect(0, 0, _W, _H, (255, 255, 255))

def _move(x, y):
  _start()
  _hide_sprite()
  d = sqrt((x - _t.x) ** 2 + (y - _t.y) ** 2)
  n = 1
  if _t.speed > 0 and _t.show:
    n = max(1, int(d / (2 + _t.speed * 3)))
  x0 = _t.x
  y0 = _t.y
  for i in range(1, n + 1):
    nx = x0 + (x - x0) * i / n
    ny = y0 + (y - y0) * i / n
    if _t.down:
      a, b = _px(_t.x, _t.y)
      c, e = _px(nx, ny)
      _line(a, b, c, e, _t.col, _t.size)
    _t.x = round(nx, 9)
    _t.y = round(ny, 9)
    if n > 1:
      _show_sprite()
      sleep(0.012)
      _hide_sprite()
  _show_sprite()

def _turn(a):
  _start()
  _hide_sprite()
  _t.a = (_t.a + a) % 360
  _show_sprite()

def forward(d):
  r = radians(_t.a)
  _move(_t.x + d * cos(r), _t.y + d * sin(r))

def backward(d):
  forward(-d)

def left(a):
  _turn(a)

def right(a):
  _turn(-a)

fd = forward
bk = backward
back = backward
lt = left
rt = right

def goto(x, y=None):
  if y is None:
    x, y = x
  _move(float(x), float(y))

setposition = goto
setpos = goto

def setx(x):
  _move(float(x), _t.y)

def sety(y):
  _move(_t.x, float(y))

def setheading(a):
  _turn(a - _t.a)

seth = setheading

def home():
  _move(0.0, 0.0)
  setheading(0)

def position():
  return (_t.x, _t.y)

pos = position

def xcor():
  return _t.x

def ycor():
  return _t.y

def heading():
  return _t.a

def distance(x, y=None):
  if y is None:
    x, y = x
  return sqrt((x - _t.x) ** 2 + (y - _t.y) ** 2)

def towards(x, y=None):
  if y is None:
    x, y = x
  return degrees(atan2(y - _t.y, x - _t.x)) % 360

def circle(r, extent=360):
  n = max(6, min(72, int(abs(r) * abs(extent) / 360 / 3) + 6))
  w = extent / n
  if r < 0:
    w = -w
  l = 2 * abs(r) * sin(radians(abs(extent / n)) / 2)
  for i in range(n):
    _t.a = (_t.a + w / 2) % 360
    forward(l)
    _t.a = (_t.a + w / 2) % 360
  _turn(0)

def dot(size=None, c=None):
  _start()
  _hide_sprite()
  s = size if size else max(_t.size + 4, 2 * _t.size)
  k = _t.col if c is None else _conv(c)
  cx, cy = _px(_t.x, _t.y)
  r = s / 2
  for j in range(-int(r), int(r) + 1):
    h = int(sqrt(max(r * r - j * j, 0)))
    fill_rect(cx - h, cy + j, 2 * h + 1, 1, k)
  _show_sprite()

def penup():
  _t.down = False

def pendown():
  _t.down = True

pu = penup
up = penup
pd = pendown
down = pendown

def isdown():
  return _t.down

def pensize(n=None):
  if n is None:
    return _t.size
  _t.size = max(1, min(10, int(n)))

width = pensize

def speed(n=None):
  if n is None:
    return _t.speed
  _t.speed = max(0, min(10, int(n)))

def colormode(m=None):
  if m is None:
    return _t.mode
  _t.mode = 1.0 if m == 1 else 255

def _conv(c):
  if isinstance(c, (tuple, list)) and _t.mode != 255:
    c = (int(c[0] * 255), int(c[1] * 255), int(c[2] * 255))
  return _kc(c)

def color(*c):
  if not c:
    return _t.col
  if len(c) == 3:
    c = (c,)
  _hide_sprite()
  _t.col = _conv(c[0])
  if _t.drawn:
    _show_sprite()

pencolor = color

def showturtle():
  _t.show = True
  if _t.drawn:
    _hide_sprite()
    _show_sprite()

def hideturtle():
  _hide_sprite()
  _t.show = False

st = showturtle
ht = hideturtle

def isvisible():
  return _t.show

def write(s):
  _start()
  _hide_sprite()
  cx, cy = _px(_t.x, _t.y)
  draw_string(str(s), cx, cy - 14, _t.col, (255, 255, 255), True)
  _show_sprite()

def clear():
  _hide_sprite()
  fill_rect(0, 0, _W, _H, (255, 255, 255))
  _t.drawn = True
  _show_sprite()

def reset():
  _hide_sprite()
  _init()
  clear()
