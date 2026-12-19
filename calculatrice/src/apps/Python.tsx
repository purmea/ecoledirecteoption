import { useEffect, useLayoutEffect, useRef, useState, type ReactNode } from 'react'
import { useKeys, useOS, type MenuItem } from '../os/os'
import { resolve, type Resolved } from '../os/keys'
import { Row, useKeepVisible } from '../os/ui'
import { type EditState, edit, setClipboard, getClipboard } from '../os/editing'
import { usePersistent, useSettings } from '../os/store'
import type { Cmd, FromWorker, ToWorker } from './python/worker'

// ---------------------------------------------------------------- scripts
interface Script { name: string; src: string; auto: boolean }
const DEFAULT_SCRIPTS: Script[] = [
  { name: 'syracuse.py', auto: true, src: `# Suite de Syracuse
def syracuse(n):
    termes = [n]
    while n != 1:
        if n % 2 == 0:
            n = n // 2
        else:
            n = 3 * n + 1
        termes.append(n)
    return termes

def temps_de_vol(n):
    return len(syracuse(n)) - 1
` },
  { name: 'premiers.py', auto: true, src: `# Nombres premiers
def est_premier(n):
    if n < 2:
        return False
    d = 2
    while d * d <= n:
        if n % d == 0:
            return False
        d += 1
    return True

def crible(n):
    marque = [True] * (n + 1)
    liste = []
    for i in range(2, n + 1):
        if marque[i]:
            liste.append(i)
            for j in range(i * i, n + 1, i):
                marque[j] = False
    return liste
` },
  { name: 'rosace.py', auto: false, src: `# Rosace dessinée à la tortue
from turtle import *

def rosace(n, rayon):
    teintes = ['red', 'orange', 'teal', 'blue', 'purple']
    for i in range(n):
        color(teintes[i % len(teintes)])
        circle(rayon)
        left(360 / n)

speed(10)
rosace(12, 50)
` },
  { name: 'chaos.py', auto: false, src: `# Triangle de Sierpinski (jeu du chaos)
from ecran import *
from random import randint

def triangle(n):
    sommets = [(160, 8), (14, 214), (306, 214)]
    x, y = 160, 110
    for i in range(n):
        sx, sy = sommets[randint(0, 2)]
        x, y = (x + sx) // 2, (y + sy) // 2
        pixel(x, y, (13, 124, 114))

effacer()
triangle(8000)
` },
]
const modName = (n: string) => n.replace(/\.py$/, '')
const validName = (n: string) => /^[A-Za-z_][A-Za-z0-9_]*\.py$/.test(n)

// ---------------------------------------------------------------- coloration
const KW = new Set(['False', 'None', 'True', 'and', 'as', 'assert', 'break', 'class', 'continue', 'def', 'del', 'elif', 'else', 'except', 'finally', 'for', 'from', 'global', 'if', 'import', 'in', 'is', 'lambda', 'nonlocal', 'not', 'or', 'pass', 'raise', 'return', 'try', 'while', 'with', 'yield'])
const BUILTIN = new Set(['print', 'input', 'range', 'len', 'int', 'float', 'str', 'list', 'abs', 'round', 'min', 'max', 'sum', 'sorted', 'type', 'bool', 'dict', 'tuple', 'set', 'enumerate', 'zip', 'map', 'filter', 'divmod', 'pow', 'chr', 'ord', 'bin', 'hex', 'isinstance', 'reversed', 'all', 'any'])
function highlight(line: string): ReactNode[] {
  const out: ReactNode[] = []
  const re = /(#.*$)|("(?:[^"\\]|\\.)*"?|'(?:[^'\\]|\\.)*'?)|(\b\d+(?:\.\d*)?(?:[eE][-+]?\d+)?j?\b)|([A-Za-z_][A-Za-z0-9_]*)/g
  let last = 0, m: RegExpExecArray | null, k = 0
  while ((m = re.exec(line))) {
    if (m.index > last) out.push(line.slice(last, m.index))
    const [t] = m
    const cls = m[1] ? 'py-com' : m[2] ? 'py-str' : m[3] ? 'py-num' : KW.has(t) ? 'py-kw' : BUILTIN.has(t) ? 'py-fn' : null
    out.push(cls ? <span key={k++} className={cls}>{t}</span> : t)
    last = m.index + t.length
  }
  if (last < line.length) out.push(line.slice(last))
  return out
}

// ---------------------------------------------------------------- catalogue
const S = (label: string, insert: string, hint?: string): MenuItem => ({ label, insert, hint })
const CATALOG: MenuItem[] = [
  { label: 'Boucles et tests', children: [
    S('for i in range(n):', 'for i in range(§):\n    '), S('for i in range(a, b):', 'for i in range(§, ):\n    '),
    S('for x in liste:', 'for x in §:\n    '), S('while condition:', 'while §:\n    '),
    S('if condition:', 'if §:\n    '), S('if … else', 'if §:\n    \nelse:\n    '), S('elif condition:', 'elif §:\n    '),
    S('break', 'break'), S('continue', 'continue'), S('x == y', ' == '), S('x != y', ' != '), S('x < y', ' < '), S('x <= y', ' <= '), S('x > y', ' > '), S('x >= y', ' >= '),
    S('and', ' and '), S('or', ' or '), S('not', 'not '),
  ] },
  { label: 'Fonctions', children: [
    S('def fonction(x):', 'def §(x):\n    '), S('return', 'return '), S('lambda x: …', 'lambda x: '), S('global x', 'global '),
  ] },
  { label: 'Modules', children: [
    { label: 'math', children: [S('from math import *', 'from math import *'), ...['sqrt', 'exp', 'log', 'log10', 'log2', 'sin', 'cos', 'tan', 'asin', 'acos', 'atan', 'atan2', 'floor', 'ceil', 'trunc', 'fabs', 'factorial', 'gcd', 'degrees', 'radians', 'hypot'].map((f) => S(f + '(x)', f + '(§)')), S('pi', 'pi'), S('e', 'e')] },
    { label: 'random', children: [S('from random import *', 'from random import *'), S('random()', 'random()', '[0 ; 1['), S('randint(a, b)', 'randint(§, )'), S('uniform(a, b)', 'uniform(§, )'), S('choice(liste)', 'choice(§)'), S('randrange(n)', 'randrange(§)'), S('seed(n)', 'seed(§)')] },
    { label: 'cmath', children: [S('from cmath import *', 'from cmath import *'), S('phase(z)', 'phase(§)'), S('polar(z)', 'polar(§)'), S('rect(r, θ)', 'rect(§, )'), S('1j', '1j')] },
    { label: 'time', children: [S('from time import *', 'from time import *'), S('sleep(s)', 'sleep(§)'), S('monotonic()', 'time()'), S('ticks_ms()', 'ticks_ms()')] },
    { label: 'turtle', children: [S('from turtle import *', 'from turtle import *'), S('forward(d)', 'forward(§)'), S('backward(d)', 'backward(§)'), S('left(a)', 'left(§)'), S('right(a)', 'right(§)'), S('goto(x, y)', 'goto(§, )'), S('circle(r)', 'circle(§)'), S('penup()', 'penup()'), S('pendown()', 'pendown()'), S('color(c)', "color('§')"), S('pensize(e)', 'pensize(§)'), S('speed(v)', 'speed(§)'), S('setheading(a)', 'setheading(§)'), S('dot(t)', 'dot(§)'), S('write(texte)', "write('§')"), S('reset()', 'reset()')] },
    { label: 'matplotlib.pyplot', children: [S('import matplotlib.pyplot as plt', 'import matplotlib.pyplot as plt'), S('plt.plot(x, y)', 'plt.plot(§, )'), S('plt.scatter(x, y)', 'plt.scatter(§, )'), S('plt.bar(x, h)', 'plt.bar(§, )'), S('plt.hist(données)', 'plt.hist(§)'), S('plt.axis([xmin,xmax,ymin,ymax])', 'plt.axis([§])'), S('plt.text(x, y, s)', 'plt.text(§, , "")'), S('plt.arrow(x, y, dx, dy)', 'plt.arrow(§, , , )'), S('plt.grid()', 'plt.grid()'), S('plt.show()', 'plt.show()')] },
    { label: 'ecran (pixels)', children: [S('from ecran import *', 'from ecran import *'), S('pixel(x, y, c)', 'pixel(§, , (0, 0, 0))'), S('rectangle(x, y, l, h, c)', 'rectangle(§, , , , (0, 0, 0))'), S('ligne(x1, y1, x2, y2, c)', 'ligne(§, , , , (0, 0, 0))'), S('cercle(x, y, r, c)', 'cercle(§, , , (0, 0, 0))'), S('texte(s, x, y)', "texte('§', , )"), S('effacer()', 'effacer()'), S('LARGEUR, HAUTEUR', 'LARGEUR')] },
  ] },
  { label: 'Catalogue', children: [
    ...['print', 'input', 'int', 'float', 'str', 'len', 'abs', 'round', 'min', 'max', 'sum', 'sorted', 'list', 'type', 'divmod', 'pow', 'chr', 'ord', 'bin', 'hex', 'isinstance', 'enumerate', 'zip', 'reversed'].map((f) => S(f + '()', f + '(§)')),
    S('liste.append(x)', '.append(§)'), S('liste.pop()', '.pop()'), S('liste.insert(i, x)', '.insert(§, )'), S('liste.remove(x)', '.remove(§)'), S('liste.index(x)', '.index(§)'), S('liste.count(x)', '.count(§)'), S('liste.sort()', '.sort()'), S('liste.reverse()', '.reverse()'),
    S('chaine.split()', '.split(§)'), S('chaine.join(liste)', '.join(§)'), S('chaine.upper()', '.upper()'), S('chaine.lower()', '.lower()'), S('chaine.replace(a, b)', '.replace(§, )'),
    S('import', 'import '), S('from … import *', 'from § import *'), S('True', 'True'), S('False', 'False'), S('None', 'None'), S('in', ' in '), S('%', ' % '), S('//', ' // '), S('**', '**'),
  ] },
]

function definedNames(src: string): string[] {
  const out = new Set<string>()
  for (const m of src.matchAll(/^\s*def\s+([A-Za-z_]\w*)\s*\(/gm)) out.add(m[1] + '(')
  for (const m of src.matchAll(/^([A-Za-z_]\w*)\s*=(?!=)/gm)) out.add(m[1])
  return [...out]
}

// ---------------------------------------------------------------- édition multiligne
function pyInsert(s: EditState, raw: string): EditState {
  const marker = raw.indexOf('§')
  let ins = raw.replace('§', '')
  // indentation des extraits multilignes
  const lineStart = s.text.lastIndexOf('\n', s.cursor - 1) + 1
  const indent = /^ */.exec(s.text.slice(lineStart))![0]
  if (ins.includes('\n')) ins = ins.split('\n').map((l, i) => (i ? indent + l : l)).join('\n')
  if (ins === ')' && s.text[s.cursor] === ')') return { text: s.text, cursor: s.cursor + 1 }
  const text = s.text.slice(0, s.cursor) + ins + s.text.slice(s.cursor)
  let cursor = s.cursor + ins.length
  if (marker >= 0) cursor = s.cursor + raw.slice(0, marker).split('\n').map((l, i) => (i ? indent + l : l)).join('\n').length
  return { text, cursor }
}
function pyBackspace(s: EditState): EditState {
  if (s.cursor === 0) return s
  const lineStart = s.text.lastIndexOf('\n', s.cursor - 1) + 1
  const before = s.text.slice(lineStart, s.cursor)
  if (before.length && /^ +$/.test(before)) {
    const n = before.length % 4 || 4
    return { text: s.text.slice(0, s.cursor - n) + s.text.slice(s.cursor), cursor: s.cursor - n }
  }
  const pair = s.text.slice(s.cursor - 1, s.cursor + 1)
  if (pair === '()' || pair === '[]' || pair === '""' || pair === "''") return { text: s.text.slice(0, s.cursor - 1) + s.text.slice(s.cursor + 1), cursor: s.cursor - 1 }
  return { text: s.text.slice(0, s.cursor - 1) + s.text.slice(s.cursor), cursor: s.cursor - 1 }
}
function newline(s: EditState): EditState {
  const lineStart = s.text.lastIndexOf('\n', s.cursor - 1) + 1
  const line = s.text.slice(lineStart, s.cursor)
  let indent = /^ */.exec(line)![0]
  if (/:\s*(#.*)?$/.test(line)) indent += '    '
  else if (/^\s*(return|pass|break|continue)\b/.test(line) && indent.length >= 4) indent = indent.slice(4)
  return pyInsert(s, '\n' + indent)
}
function moveV(s: EditState, d: number): EditState {
  const lines = s.text.split('\n')
  let pos = 0, li = 0
  for (; li < lines.length; li++) { if (s.cursor <= pos + lines[li].length) break; pos += lines[li].length + 1 }
  const col = s.cursor - pos
  const nl = li + d
  if (nl < 0 || nl >= lines.length) return { ...s, cursor: d < 0 ? 0 : s.text.length }
  let np = 0
  for (let i = 0; i < nl; i++) np += lines[i].length + 1
  return { ...s, cursor: np + Math.min(col, lines[nl].length) }
}
function applyPy(s: EditState, r: Resolved, multiline: boolean): EditState | null {
  const lineStart = s.text.lastIndexOf('\n', s.cursor - 1) + 1
  let lineEnd = s.text.indexOf('\n', s.cursor); if (lineEnd < 0) lineEnd = s.text.length
  switch (r.action) {
    case 'text': return pyInsert(s, r.text ?? '')
    case 'backspace': return pyBackspace(s)
    case 'left': return { ...s, cursor: Math.max(0, s.cursor - 1) }
    case 'right': return { ...s, cursor: Math.min(s.text.length, s.cursor + 1) }
    case 'lineStart': return { ...s, cursor: lineStart }
    case 'lineEnd': return { ...s, cursor: lineEnd }
    case 'up': return multiline ? moveV(s, -1) : null
    case 'down': return multiline ? moveV(s, 1) : null
    case 'pageUp': return multiline ? moveV(s, -8) : null
    case 'pageDown': return multiline ? moveV(s, 8) : null
    case 'clear': return multiline ? { text: s.text.slice(0, lineStart) + s.text.slice(lineEnd), cursor: lineStart } : edit()
    case 'copy': setClipboard(multiline ? s.text.slice(lineStart, lineEnd) : s.text); return s
    case 'cut': setClipboard(multiline ? s.text.slice(lineStart, lineEnd) : s.text); return multiline ? { text: s.text.slice(0, lineStart) + s.text.slice(lineEnd), cursor: lineStart } : edit()
    case 'paste': return pyInsert(s, getClipboard())
    case 'xnt': return pyInsert(s, 'x')
  }
  return null
}

// ---------------------------------------------------------------- dessin
function drawOps(ctx: CanvasRenderingContext2D, ops: unknown[][]) {
  for (const o of ops) {
    const [op, ...a] = o as [string, ...unknown[]]
    const n = (i: number) => Number(a[i])
    switch (op) {
      case 'clear': ctx.fillStyle = String(a[0]); ctx.fillRect(0, 0, 320, 222); break
      case 'pixel': ctx.fillStyle = String(a[2]); ctx.fillRect(n(0), n(1), 1, 1); break
      case 'rect': ctx.fillStyle = String(a[4]); ctx.fillRect(n(0), n(1), n(2), n(3)); break
      case 'line': ctx.strokeStyle = String(a[4]); ctx.lineWidth = n(5) || 1; ctx.lineCap = 'round'; ctx.beginPath(); ctx.moveTo(n(0), n(1)); ctx.lineTo(n(2), n(3)); ctx.stroke(); break
      case 'circle': ctx.beginPath(); ctx.arc(n(0), n(1), Math.max(0.5, n(2)), 0, Math.PI * 2); if (a[4]) { ctx.fillStyle = String(a[3]); ctx.fill() } else { ctx.strokeStyle = String(a[3]); ctx.lineWidth = 1; ctx.stroke() } break
      case 'text': {
        ctx.font = '12px "IBM Plex Mono", monospace'; ctx.textBaseline = 'top'; ctx.textAlign = 'left'
        if (a[4]) { ctx.fillStyle = String(a[4]); ctx.fillRect(n(1), n(2), ctx.measureText(String(a[0])).width, 14) }
        ctx.fillStyle = String(a[3]); ctx.fillText(String(a[0]), n(1), n(2) + 1); break
      }
      case 'label': {
        ctx.font = '9px "IBM Plex Mono", monospace'; ctx.fillStyle = String(a[3])
        if (a[4] === 'top') { ctx.textAlign = 'center'; ctx.textBaseline = 'top' } else { ctx.textAlign = 'left'; ctx.textBaseline = 'middle' }
        ctx.fillText(String(a[0]), n(1), n(2)); break
      }
      case 'arrow': {
        const [x1, y1, x2, y2] = [n(0), n(1), n(2), n(3)]
        ctx.strokeStyle = ctx.fillStyle = String(a[4]); ctx.lineWidth = 1.3
        ctx.beginPath(); ctx.moveTo(x1, y1); ctx.lineTo(x2, y2); ctx.stroke()
        const t = Math.atan2(y2 - y1, x2 - x1)
        ctx.beginPath(); ctx.moveTo(x2, y2); ctx.lineTo(x2 - 7 * Math.cos(t - 0.4), y2 - 7 * Math.sin(t - 0.4)); ctx.lineTo(x2 - 7 * Math.cos(t + 0.4), y2 - 7 * Math.sin(t + 0.4)); ctx.closePath(); ctx.fill()
        break
      }
    }
  }
}

// ---------------------------------------------------------------- console
type LogItem = { kind: 'out' | 'err' | 'cmd'; text: string }
interface Batch { cmds: Cmd[]; inputs: string[]; chars: number }
interface Session { batches: Batch[]; seed: number; worker: Worker | null; dirty: boolean }
const cpLen = (s: string) => [...s].length

function Console({ scripts, initial, onExit }: { scripts: Script[]; initial: Cmd[]; onExit: () => void }) {
  const os = useOS()
  const st = useSettings()
  const [log, setLog] = useState<LogItem[]>([])
  const [line, setLine] = useState<EditState>(edit())
  const [state, setState] = useState<'idle' | 'running' | 'input'>('idle')
  const [hist, setHist] = useState<string[]>([])
  const [hi, setHi] = useState(-1)
  const [showCanvas, setShowCanvas] = useState(false)
  const sess = useRef<Session>({ batches: [], seed: Math.floor(Math.random() * 1e9), worker: null, dirty: false })
  const cur = () => sess.current.batches[sess.current.batches.length - 1]
  const canvas = useRef<HTMLCanvasElement>(null)
  const box = useRef<HTMLDivElement>(null)
  const stateRef = useRef(state); stateRef.current = state

  const append = (kind: LogItem['kind'], text: string) => setLog((l) => {
    if (!text) return l
    const last = l[l.length - 1]
    if (last && last.kind === kind && kind !== 'cmd' && !last.text.endsWith('\n')) return [...l.slice(0, -1), { kind, text: last.text + text }]
    if (last && last.kind === kind && kind === 'out') return [...l.slice(0, -1), { kind, text: last.text + text }]
    const nl = [...l, { kind, text }]
    return nl.length > 400 ? nl.slice(-400) : nl
  })
  const ctx2d = () => canvas.current?.getContext('2d') ?? null

  function onMessage(m: FromWorker) {
    const s = sess.current
    if (m.type === 'out') {
      const b = cur(); if (b) b.chars += cpLen(m.text)
      const err = /Traceback|Error:|Exception:/.test(m.text)
      append(err ? 'err' : 'out', m.text)
    } else if (m.type === 'draw') {
      const c = ctx2d(); if (c) drawOps(c, m.ops)
      if (m.fresh) setShowCanvas(true)
    } else if (m.type === 'input') {
      s.dirty = true; setState('input'); setLine(edit())
    } else if (m.type === 'done') setState('idle')
  }
  function newWorker(): Worker {
    const w = new Worker(new URL('./python/worker.ts', import.meta.url), { type: 'module' })
    w.onmessage = (e: MessageEvent<FromWorker>) => { if (sess.current.worker === w) onMessage(e.data) }
    w.onerror = (e) => { if (sess.current.worker === w) { append('err', `Impossible de démarrer Python (${e.message || 'erreur'})\n`); setState('idle'); sess.current.worker = null } }
    return w
  }
  const files = () => scripts.map((x) => ({ name: x.name, src: x.src }))
  function post(msg: Omit<ToWorker, 'type' | 'seed' | 'files'>) {
    const s = sess.current
    if (!s.worker) s.worker = newWorker()
    s.worker.postMessage({ type: 'run', seed: s.seed, files: files(), ...msg } satisfies ToWorker)
  }
  function replay() {
    const s = sess.current
    s.worker?.terminate(); s.worker = null
    const c = ctx2d(); if (c) { c.fillStyle = '#fff'; c.fillRect(0, 0, 320, 222) }
    post({ cmds: s.batches.flatMap((b) => b.cmds), inputs: s.batches.flatMap((b) => b.inputs), skip: s.batches.reduce((a, b) => a + b.chars, 0) })
    s.dirty = false
  }
  function run(cmds: Cmd[]) {
    const s = sess.current
    s.batches.push({ cmds, inputs: [], chars: 0 })
    setState('running')
    if (s.worker && !s.dirty) post({ cmds, inputs: [], skip: 0 })
    else replay()
  }
  function interrupt() {
    const s = sess.current
    s.worker?.terminate(); s.worker = null
    s.batches.pop()
    s.dirty = true
    append('err', (stateRef.current === 'input' ? '\n' : '') + 'KeyboardInterrupt\n')
    setState('idle')
  }

  useEffect(() => {
    if (initial.length) run(initial)
    return () => { sess.current.worker?.terminate() }
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [])
  useLayoutEffect(() => { const b = box.current; if (b) b.scrollTop = b.scrollHeight }, [log, line, state])
  useLayoutEffect(() => {
    const c = canvas.current
    if (!c) return
    c.width = 640; c.height = 444
    const g = c.getContext('2d')!
    g.setTransform(2, 0, 0, 2, 0, 0); g.fillStyle = '#fff'; g.fillRect(0, 0, 320, 222)
  }, [])

  useKeys((ev) => {
    const r = resolve(ev, 'python')
    if (showCanvas) {
      if (state === 'running' && r.action === 'back') { interrupt(); setShowCanvas(false); return true }
      if (state !== 'running' && (r.action === 'back' || r.action === 'ok' || r.action === 'exe')) setShowCanvas(false)
      return true
    }
    if (state === 'running') { if (r.action === 'back') interrupt(); return true }
    if (r.action === 'back') {
      if (state === 'input') { interrupt(); return true }
      onExit(); return true
    }
    if (r.action === 'exe' || r.action === 'ok') {
      const t = line.text
      if (state === 'input') {
        const b = cur()
        b.inputs.push(t)
        b.chars += cpLen(t) + 1
        append('out', t + '\n')
        setLine(edit()); setState('running')
        replay()
        return true
      }
      if (!t.trim()) return true
      append('cmd', t)
      setHist((h) => [...h.filter((x) => x !== t), t].slice(-30)); setHi(-1)
      setLine(edit())
      run([{ src: t, name: '<console>', single: true }])
      return true
    }
    if (state === 'idle' && (r.action === 'up' || r.action === 'down')) {
      if (!hist.length) return true
      const ni = r.action === 'up' ? (hi < 0 ? hist.length - 1 : Math.max(0, hi - 1)) : hi < 0 ? -1 : hi + 1
      if (ni < 0 || ni >= hist.length) { setHi(-1); setLine(edit()) } else { setHi(ni); setLine(edit(hist[ni])) }
      return true
    }
    if (r.action === 'toolbox') { os.openMenu({ title: 'Outils', items: CATALOG, onInsert: (t) => setLine((l) => pyInsert(l, t.replace(/\n\s*/g, ' '))) }); return true }
    if (r.action === 'var') {
      const names = scripts.flatMap((x) => definedNames(x.src))
      if (!names.length) { os.toast('Aucune fonction ni variable définie'); return true }
      os.openMenu({ title: 'Variables', items: names.map((n) => ({ label: n, insert: n.endsWith('(') ? n + '§)' : n })), onInsert: (t) => setLine((l) => pyInsert(l, t)) })
      return true
    }
    const n = applyPy(line, r, false)
    if (n) setLine(n)
    return true
  })

  const small = st.pyFont === 'small'
  return (
    <div style={{ position: 'relative', flex: 1, display: 'flex', flexDirection: 'column', minHeight: 0 }}>
      <div className={'console' + (small ? ' small' : '')} ref={box}>
        {log.map((l, i) => {
          const isLast = i === log.length - 1
          if (l.kind === 'cmd') return <div key={i} className="prompt">{'>>> '}{l.text}</div>
          const text = isLast && state === 'input' ? l.text : l.text.replace(/\n$/, '')
          return <div key={i} className={l.kind === 'err' ? 'err' : ''} style={isLast && state === 'input' ? { display: 'inline' } : undefined}>{text}</div>
        })}
        {state === 'input' && <span className="py-inline">{line.text.slice(0, line.cursor)}<span className="caret" />{line.text.slice(line.cursor)}</span>}
        {state === 'idle' && (
          <div className="py-inputline"><span className="prompt">{'>>> '}</span><span>{line.text.slice(0, line.cursor)}<span className="caret" />{line.text.slice(line.cursor)}</span></div>
        )}
        {state === 'running' && <div className="py-running">Exécution en cours… <span>(retour : interrompre)</span></div>}
      </div>
      <div className="py-canvas" style={{ display: showCanvas ? 'block' : 'none' }}><canvas ref={canvas} /></div>
    </div>
  )
}

// ---------------------------------------------------------------- éditeur
function Editor({ script, onSave, onClose }: { script: Script; onSave: (src: string) => void; onClose: () => void }) {
  const os = useOS()
  const st = useSettings()
  const [ed, setEd] = useState<EditState>(() => ({ text: script.src, cursor: 0 }))
  const box = useRef<HTMLDivElement>(null)
  const lines = ed.text.split('\n')
  let pos = 0, cl = 0
  for (; cl < lines.length; cl++) { if (ed.cursor <= pos + lines[cl].length) break; pos += lines[cl].length + 1 }
  const col = ed.cursor - pos

  useLayoutEffect(() => {
    const b = box.current
    if (!b) return
    const cur = b.querySelector('.code-line.cur') as HTMLElement | null
    const caret = b.querySelector('.code-line.cur .caret') as HTMLElement | null
    if (cur) {
      if (cur.offsetTop < b.scrollTop) b.scrollTop = cur.offsetTop
      else if (cur.offsetTop + cur.offsetHeight > b.scrollTop + b.clientHeight) b.scrollTop = cur.offsetTop + cur.offsetHeight - b.clientHeight
    }
    if (caret) {
      const x = caret.offsetLeft
      if (x < b.scrollLeft + 30) b.scrollLeft = Math.max(0, x - 60)
      else if (x > b.scrollLeft + b.clientWidth - 12) b.scrollLeft = x - b.clientWidth + 40
    }
  }, [ed])
  useEffect(() => { onSave(ed.text) }, [ed.text]) // eslint-disable-line react-hooks/exhaustive-deps

  useKeys((ev) => {
    const r = resolve(ev, 'python')
    if (r.action === 'back') { onClose(); return true }
    if (r.action === 'exe' || r.action === 'ok') { setEd(newline(ed)); return true }
    if (r.action === 'toolbox') { os.openMenu({ title: 'Outils', items: CATALOG, onInsert: (t) => setEd((e) => pyInsert(e, t)) }); return true }
    if (r.action === 'var') {
      const names = definedNames(ed.text)
      if (!names.length) { os.toast('Aucune fonction ni variable définie'); return true }
      os.openMenu({ title: 'Variables', items: names.map((n) => ({ label: n, insert: n.endsWith('(') ? n + '§)' : n })), onInsert: (t) => setEd((e) => pyInsert(e, t)) })
      return true
    }
    const n = applyPy(ed, r, true)
    if (n) setEd(n)
    return true
  })

  return (
    <div className={'code' + (st.pyFont === 'small' ? ' small' : '')} ref={box}>
      {lines.map((l, i) => (
        <div key={i} className={'code-line' + (i === cl ? ' cur' : '')}>
          <span className="code-ln">{i + 1}</span>
          <span className="code-tx">
            {i === cl ? <>{highlight(l.slice(0, col))}<span className="caret" />{highlight(l.slice(col))}</> : highlight(l)}
            {'\u200b'}
          </span>
        </div>
      ))}
    </div>
  )
}

// ---------------------------------------------------------------- application
export default function Python() {
  const os = useOS()
  const [scripts, setScripts] = usePersistent<Script[]>('py:scripts', DEFAULT_SCRIPTS)
  const [view, setView] = useState<{ k: 'list' } | { k: 'edit'; i: number } | { k: 'console'; cmds: Cmd[] }>({ k: 'list' })
  const [sel, setSel] = useState(0)
  const ref = useKeepVisible(sel)
  const n = scripts.length

  useEffect(() => { os.setTitle(view.k === 'edit' ? scripts[view.i]?.name ?? 'PYTHON' : view.k === 'console' ? 'CONSOLE PYTHON' : 'PYTHON') })

  const autoImports = (): Cmd[] => scripts.filter((s) => s.auto).map((s) => ({ src: `from ${modName(s.name)} import *`, name: '<console>', single: false }))
  function openConsole(extra: Cmd[] = []) { setView({ k: 'console', cmds: [...autoImports(), ...extra] }) }
  function rename(i: number) {
    os.prompt('Nom du script', scripts[i].name, (v) => {
      let nm = v.trim(); if (!nm.endsWith('.py')) nm += '.py'
      if (!validName(nm)) { os.toast('Nom non valide'); return }
      if (scripts.some((s, j) => j !== i && s.name === nm)) { os.toast('Ce nom est déjà utilisé'); return }
      setScripts(scripts.map((s, j) => (j === i ? { ...s, name: nm } : s)))
    })
  }
  function addScript() {
    let k = 1
    while (scripts.some((s) => s.name === `script${k}.py`)) k++
    const nm = `script${k}.py`
    setScripts([...scripts, { name: nm, src: '', auto: true }])
    setSel(n)
    os.prompt('Nom du nouveau script', nm, (v) => {
      let name = v.trim() || nm; if (!name.endsWith('.py')) name += '.py'
      if (!validName(name) || scripts.some((s) => s.name === name)) { os.toast('Nom non valide : ' + nm + ' conservé'); name = nm }
      setScripts((ss) => ss.map((s) => (s.name === nm ? { ...s, name } : s)))
      setView({ k: 'edit', i: n })
    })
  }
  function options(i: number) {
    const s = scripts[i]
    os.openMenu({ title: s.name, items: [
      { label: 'Modifier le script', run: () => setView({ k: 'edit', i }) },
      { label: 'Exécuter le script', run: () => openConsole([{ src: s.src, name: s.name, single: false }]) },
      { label: 'Renommer', run: () => rename(i) },
      { label: s.auto ? 'Ne plus importer dans la console' : 'Importer dans la console', hint: s.auto ? 'activé' : 'désactivé', run: () => setScripts(scripts.map((x, j) => (j === i ? { ...x, auto: !x.auto } : x))) },
      { label: 'Dupliquer', run: () => {
        let k = 1, nm = ''
        do { nm = `${modName(s.name)}_${k++}.py` } while (scripts.some((x) => x.name === nm))
        setScripts([...scripts.slice(0, i + 1), { ...s, name: nm }, ...scripts.slice(i + 1)])
      } },
      { label: 'Supprimer', run: () => os.confirm(`Supprimer ${s.name} ?`, () => { setScripts(scripts.filter((_, j) => j !== i)); setSel(Math.max(0, i - 1)) }) },
    ] })
  }

  useKeys((ev) => {
    if (view.k !== 'list') return false
    const r = resolve(ev, 'nav')
    if (r.action === 'up') setSel(Math.max(0, sel - 1))
    else if (r.action === 'down') setSel(Math.min(n + 1, sel + 1))
    else if (r.action === 'ok' || r.action === 'exe') {
      if (sel < n) setView({ k: 'edit', i: sel })
      else if (sel === n) addScript()
      else openConsole()
    } else if ((r.action === 'toolbox' || r.action === 'right') && sel < n) options(sel)
    else if (r.action === 'backspace' && sel < n) { const s = scripts[sel]; os.confirm(`Supprimer ${s.name} ?`, () => { setScripts(scripts.filter((_, j) => j !== sel)); setSel(Math.max(0, sel - 1)) }) }
    else return false
    return true
  })

  if (view.k === 'edit') {
    const i = view.i
    return <Editor key={i} script={scripts[i]} onSave={(src) => setScripts((ss) => ss.map((s, j) => (j === i ? { ...s, src } : s)))} onClose={() => { setView({ k: 'list' }); setSel(i) }} />
  }
  if (view.k === 'console') return <Console scripts={scripts} initial={view.cmds} onExit={() => setView({ k: 'list' })} />

  return (
    <div className="scroll" ref={ref}>
      <div className="list">
        {scripts.map((s, i) => (
          <Row key={s.name} selected={i === sel} value={<span className="py-dots">•••</span>}>
            <span className="py-file">py</span>{s.name}{!s.auto && <span className="py-noauto">non importé</span>}
          </Row>
        ))}
        <Row selected={sel === n} className="add">+ Ajouter un script</Row>
      </div>
      <div style={{ padding: '0 6px 6px' }}>
        <div className={'btn wide py-console-btn' + (sel === n + 1 ? ' sel' : '')}>{'>_'}&nbsp; Console d'exécution</div>
      </div>
      <div className="note">OK : modifier · outils ou → : options du script (exécuter, renommer…)</div>
    </div>
  )
}
