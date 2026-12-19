// Clavier : noms des touches, libellés et texte produit.
export type KeyName =
  | 'left' | 'up' | 'down' | 'right' | 'ok' | 'back' | 'home' | 'power'
  | 'shift' | 'alpha' | 'xnt' | 'var' | 'toolbox' | 'backspace'
  | 'exp' | 'ln' | 'log' | 'imag' | 'comma' | 'pow'
  | 'sin' | 'cos' | 'tan' | 'pi' | 'sqrt' | 'square'
  | 'd7' | 'd8' | 'd9' | 'lpar' | 'rpar'
  | 'd4' | 'd5' | 'd6' | 'mul' | 'div'
  | 'd1' | 'd2' | 'd3' | 'plus' | 'minus'
  | 'd0' | 'dot' | 'ee' | 'ans' | 'exe'

export type Alpha = 'off' | 'lower' | 'upper' | 'lockLower' | 'lockUpper'

export interface KeyEvent {
  key: KeyName | 'char'
  shift: boolean
  alpha: Alpha
  char?: string // touche tapée au clavier physique
}

// Actions « spéciales » produites par shift
export type Action =
  | 'left' | 'right' | 'up' | 'down' | 'ok' | 'back' | 'exe' | 'backspace' | 'clear'
  | 'toolbox' | 'var' | 'copy' | 'paste' | 'cut' | 'xnt' | 'text' | 'none'
  | 'home' | 'power' | 'shift' | 'alpha' | 'pageUp' | 'pageDown' | 'lineStart' | 'lineEnd'

export interface Resolved { action: Action; text?: string }

const LETTERS: Partial<Record<KeyName, string>> = {
  exp: 'a', ln: 'b', log: 'c', imag: 'd', comma: 'e', pow: 'f',
  sin: 'g', cos: 'h', tan: 'i', pi: 'j', sqrt: 'k', square: 'l',
  d7: 'm', d8: 'n', d9: 'o', lpar: 'p', rpar: 'q',
  d4: 'r', d5: 's', d6: 't', mul: 'u', div: 'v',
  d1: 'w', d2: 'x', d3: 'y', plus: 'z', minus: ' ',
}
const ALPHA_EXTRA: Partial<Record<KeyName, string>> = {
  d0: '?', dot: '!', ee: "'", ans: '"', xnt: ':', var: ';', toolbox: '"', exe: '\n',
}

const MATH: Partial<Record<KeyName, string>> = {
  exp: 'e^(§)', ln: 'ln(§)', log: 'log(§)', imag: 'i', comma: ',', pow: '^(§)',
  sin: 'sin(§)', cos: 'cos(§)', tan: 'tan(§)', pi: 'π', sqrt: '√(§)', square: '^2',
  d7: '7', d8: '8', d9: '9', lpar: '(', rpar: ')',
  d4: '4', d5: '5', d6: '6', mul: '×', div: '÷',
  d1: '1', d2: '2', d3: '3', plus: '+', minus: '-',
  d0: '0', dot: '.', ee: 'ᴇ', ans: 'ans',
}
const MATH_SHIFT: Partial<Record<KeyName, string>> = {
  exp: '[', ln: ']', log: '{', imag: '}', comma: ';', pow: '→',
  sin: 'asin(§)', cos: 'acos(§)', tan: 'atan(§)', pi: '=', sqrt: '<', square: '>',
  lpar: '|§|', rpar: '!', mul: '×', div: '÷', ans: '!',
}
const PY: Partial<Record<KeyName, string>> = {
  exp: 'exp(§)', ln: 'log(§)', log: 'log10(§)', imag: '1j', comma: ',', pow: '**',
  sin: 'sin(§)', cos: 'cos(§)', tan: 'tan(§)', pi: 'pi', sqrt: 'sqrt(§)', square: '**2',
  d7: '7', d8: '8', d9: '9', lpar: '(', rpar: ')',
  d4: '4', d5: '5', d6: '6', mul: '*', div: '/',
  d1: '1', d2: '2', d3: '3', plus: '+', minus: '-',
  d0: '0', dot: '.', ee: 'e', ans: 'ans', xnt: 'x',
}
const PY_SHIFT: Partial<Record<KeyName, string>> = {
  exp: '[', ln: ']', log: '{', imag: '}', comma: '_', pow: '%',
  sin: 'asin(§)', cos: 'acos(§)', tan: 'atan(§)', pi: '=', sqrt: '<', square: '>',
  lpar: '#', rpar: '"', ans: "'", mul: '&', div: '//',
}

export type TextMode = 'math' | 'python' | 'nav'

export function resolve(ev: KeyEvent, mode: TextMode): Resolved {
  if (ev.key === 'char') return { action: 'text', text: ev.char }
  const k = ev.key
  switch (k) {
    case 'left': return { action: ev.shift ? 'lineStart' : 'left' }
    case 'right': return { action: ev.shift ? 'lineEnd' : 'right' }
    case 'up': return { action: ev.shift ? 'pageUp' : 'up' }
    case 'down': return { action: ev.shift ? 'pageDown' : 'down' }
    case 'ok': return { action: 'ok' }
    case 'back': return { action: 'back' }
    case 'home': return { action: 'home' }
    case 'power': return { action: 'power' }
    case 'shift': return { action: 'shift' }
    case 'alpha': return { action: 'alpha' }
    case 'exe': return { action: 'exe' }
    case 'backspace': return { action: ev.shift ? 'clear' : 'backspace' }
  }
  if (ev.alpha !== 'off') {
    const upper = ev.alpha === 'upper' || ev.alpha === 'lockUpper'
    const l = LETTERS[k]
    if (l) return { action: 'text', text: upper ? l.toUpperCase() : l }
    const x = ALPHA_EXTRA[k]
    if (x) return { action: 'text', text: x }
  }
  if (ev.shift) {
    if (k === 'xnt') return { action: 'cut' }
    if (k === 'var') return { action: 'copy' }
    if (k === 'toolbox') return { action: 'paste' }
    const t = (mode === 'python' ? PY_SHIFT : MATH_SHIFT)[k]
    if (t) return { action: 'text', text: t }
  }
  if (k === 'toolbox') return { action: 'toolbox' }
  if (k === 'var') return { action: 'var' }
  if (k === 'xnt') return { action: 'xnt' }
  const t = (mode === 'python' ? PY : MATH)[k]
  if (t) return { action: 'text', text: t }
  return { action: 'none' }
}

// Clavier physique -> touche
export function physicalKey(e: KeyboardEvent): { key: KeyName | 'char'; char?: string } | null {
  switch (e.key) {
    case 'ArrowLeft': return { key: 'left' }
    case 'ArrowRight': return { key: 'right' }
    case 'ArrowUp': return { key: 'up' }
    case 'ArrowDown': return { key: 'down' }
    case 'Enter': return { key: 'exe' }
    case 'Escape': return { key: 'back' }
    case 'Backspace': return { key: 'backspace' }
    case 'Home': case 'F1': return { key: 'home' }
    case 'F2': return { key: 'toolbox' }
    case 'F3': return { key: 'var' }
    case 'Tab': return { key: 'ok' }
  }
  if (e.key.length === 1 && !e.ctrlKey && !e.metaKey) return { key: 'char', char: e.key }
  return null
}

// Libellés des touches du pavé
export interface KeyCap { key: KeyName; main: string; shift?: string; alpha?: string; kind?: 'fn' | 'num' | 'op' | 'exe' | 'mod' }
export const KEY_ROWS: KeyCap[][] = [
  [
    { key: 'shift', main: 'shift', kind: 'mod' },
    { key: 'alpha', main: 'alpha', kind: 'mod', shift: 'A' },
    { key: 'xnt', main: 'x,n,t', shift: 'couper', alpha: ':' },
    { key: 'var', main: 'var', shift: 'copier', alpha: ';' },
    { key: 'toolbox', main: 'outils', shift: 'coller', alpha: '"' },
    { key: 'backspace', main: '⌫', shift: 'effacer' },
  ],
  [
    { key: 'exp', main: 'eˣ', shift: '[', alpha: 'a' },
    { key: 'ln', main: 'ln', shift: ']', alpha: 'b' },
    { key: 'log', main: 'log', shift: '{', alpha: 'c' },
    { key: 'imag', main: 'i', shift: '}', alpha: 'd' },
    { key: 'comma', main: ',', shift: ';', alpha: 'e' },
    { key: 'pow', main: 'xʸ', shift: '→', alpha: 'f' },
  ],
  [
    { key: 'sin', main: 'sin', shift: 'sin⁻¹', alpha: 'g' },
    { key: 'cos', main: 'cos', shift: 'cos⁻¹', alpha: 'h' },
    { key: 'tan', main: 'tan', shift: 'tan⁻¹', alpha: 'i' },
    { key: 'pi', main: 'π', shift: '=', alpha: 'j' },
    { key: 'sqrt', main: '√', shift: '<', alpha: 'k' },
    { key: 'square', main: 'x²', shift: '>', alpha: 'l' },
  ],
  [
    { key: 'd7', main: '7', alpha: 'm', kind: 'num' },
    { key: 'd8', main: '8', alpha: 'n', kind: 'num' },
    { key: 'd9', main: '9', alpha: 'o', kind: 'num' },
    { key: 'lpar', main: '(', shift: '|x|', alpha: 'p', kind: 'num' },
    { key: 'rpar', main: ')', shift: '!', alpha: 'q', kind: 'num' },
  ],
  [
    { key: 'd4', main: '4', alpha: 'r', kind: 'num' },
    { key: 'd5', main: '5', alpha: 's', kind: 'num' },
    { key: 'd6', main: '6', alpha: 't', kind: 'num' },
    { key: 'mul', main: '×', alpha: 'u', kind: 'op' },
    { key: 'div', main: '÷', alpha: 'v', kind: 'op' },
  ],
  [
    { key: 'd1', main: '1', alpha: 'w', kind: 'num' },
    { key: 'd2', main: '2', alpha: 'x', kind: 'num' },
    { key: 'd3', main: '3', alpha: 'y', kind: 'num' },
    { key: 'plus', main: '+', alpha: 'z', kind: 'op' },
    { key: 'minus', main: '−', alpha: '␣', kind: 'op' },
  ],
  [
    { key: 'd0', main: '0', alpha: '?', kind: 'num' },
    { key: 'dot', main: '.', alpha: '!', kind: 'num' },
    { key: 'ee', main: '×10ˣ', kind: 'num' },
    { key: 'ans', main: 'ans', shift: '!', kind: 'num' },
    { key: 'exe', main: 'EXE', kind: 'exe' },
  ],
]
