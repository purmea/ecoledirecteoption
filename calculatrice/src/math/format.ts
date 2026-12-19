// Mise en forme des résultats : nombres, formes exactes, arbres d'affichage.
import type { Node } from './parser'
import type { Val, Num } from './evaluate'
import { MathErr } from './evaluate'
import { approxRat, type Rat, bitlen } from './rational'

export type ResultFormat = 'dec' | 'sci' | 'eng'
export interface FmtOpts { format: ResultFormat; digits: number; cplx: 'real' | 'alg' | 'exp'; angle: 'rad' | 'deg' | 'grad' }

// ---------- nombres décimaux ----------
export function fmtReal(x: number, o: Pick<FmtOpts, 'format' | 'digits'>): string {
  if (Number.isNaN(x)) return 'indéfini'
  if (x === Infinity) return '∞'
  if (x === -Infinity) return '-∞'
  if (x === 0) return '0'
  const digits = Math.max(1, Math.min(14, o.digits))
  const sign = x < 0 ? '-' : ''
  const [ms, es] = Math.abs(x).toExponential(digits - 1).split('e')
  let E = parseInt(es, 10)
  let D = ms.replace('.', '')
  D = D.replace(/0+$/, '') || '0'
  if (o.format === 'dec' && E >= -4 && E < digits) {
    if (E >= 0) {
      const ip = D.slice(0, E + 1).padEnd(E + 1, '0')
      const fp = D.slice(E + 1)
      return sign + ip + (fp ? '.' + fp : '')
    }
    return sign + '0.' + '0'.repeat(-E - 1) + D
  }
  let shift = 0
  if (o.format === 'eng') { shift = ((E % 3) + 3) % 3; E -= shift }
  const ip = D.slice(0, shift + 1).padEnd(shift + 1, '0')
  const fp = D.slice(shift + 1)
  return sign + ip + (fp ? '.' + fp : '') + 'ᴇ' + E
}

// ---------- reconnaissance des formes exactes ----------
const SQUAREFREE: number[] = []
for (let n = 2; n <= 600; n++) {
  let ok = true
  for (let k = 2; k * k <= n; k++) if (n % (k * k) === 0) { ok = false; break }
  if (ok) SQUAREFREE.push(n)
}
const T = (s: string): Node => ({ t: 'num', s })
const sym = (name: string): Node => ({ t: 'sym', name })
const mulN = (a: Node, b: Node): Node => ({ t: 'bin', op: '*', a, b, imp: true })
const divN = (a: Node, b: Node): Node => ({ t: 'bin', op: '/', a, b })
const negN = (a: Node): Node => ({ t: 'neg', a })

function fracNode(p: number, q: number, factor?: Node): Node {
  const ap = Math.abs(p)
  let top: Node = factor ? (ap === 1 ? factor : mulN(T(String(ap)), factor)) : T(String(ap))
  let n: Node = q === 1 ? top : divN(top, T(String(q)))
  if (p < 0) n = negN(n)
  return n
}

// renvoie un nœud exact pour x, ou null
export function recognize(x: number): Node | null {
  if (!isFinite(x)) return null
  if (Math.abs(x) < 1e-14) return T('0')
  const tol = 1e-12
  const r = approxRat(x, 1000, tol)
  if (r && Math.abs(r[0]) < 1e9) return fracNode(r[0], r[1])
  const rp = approxRat(x / Math.PI, 1000, tol)
  if (rp && Math.abs(rp[0]) < 1e6) return fracNode(rp[0], rp[1], sym('π'))
  for (const n of SQUAREFREE) {
    const rs = approxRat(x / Math.sqrt(n), 1000, tol)
    if (rs && Math.abs(rs[0]) < 1e6) return fracNode(rs[0], rs[1], { t: 'call', name: 'sqrt', args: [T(String(n))] })
  }
  return null
}

function ratNode(q: Rat): Node {
  const neg = q.n < 0n
  const n = neg ? -q.n : q.n
  let node: Node = q.d === 1n ? T(n.toString()) : divN(T(n.toString()), T(q.d.toString()))
  if (neg) node = negN(node)
  return node
}
const ratTooLong = (q: Rat) => bitlen(q.n) + bitlen(q.d) > 140

function complexNode(re: Node | null, im: Node | null, imNeg: boolean): Node {
  const iN = sym('i')
  let imPart: Node | null = null
  if (im) {
    const abs = im.t === 'neg' ? im.a : im
    imPart = abs.t === 'num' && abs.s === '1' ? iN : abs.t === 'bin' && abs.op === '/' ? divN(abs.a.t === 'num' && abs.a.s === '1' ? iN : mulN(abs.a, iN), abs.b) : mulN(abs, iN)
  }
  if (!re) return imPart ? (imNeg ? negN(imPart) : imPart) : T('0')
  if (!imPart) return re
  return { t: 'bin', op: imNeg ? '-' : '+', a: re, b: imPart }
}

const isZeroNode = (n: Node | null) => !n || (n.t === 'num' && n.s === '0')

// Forme exacte (ou null si inutile / indisponible)
export function exactNode(v: Num): Node | null {
  if (v.ex === 2) {
    if (ratTooLong(v.q!) || (v.qi && ratTooLong(v.qi))) return null
    const re = v.q!.n === 0n ? null : ratNode(v.q!)
    if (!v.qi) return re ?? T('0')
    const imNeg = v.qi.n < 0n
    const im = ratNode(imNeg ? { n: -v.qi.n, d: v.qi.d } : v.qi)
    return complexNode(re, im, imNeg)
  }
  if (v.ex === 1) {
    const re = v.re === 0 ? null : recognize(v.re)
    if (v.re !== 0 && !re) return null
    if (Math.abs(v.im) < 1e-14 * Math.max(1, Math.abs(v.re))) return re ?? T('0')
    const im = recognize(Math.abs(v.im))
    if (!im) return null
    return complexNode(isZeroNode(re) ? null : re, im, v.im < 0)
  }
  return null
}

// Forme approchée
export function approxNode(v: Num, o: FmtOpts): Node {
  const f = (x: number) => fmtReal(x, o)
  const im = Math.abs(v.im) < 1e-14 * Math.max(1, Math.abs(v.re)) ? 0 : v.im
  const re = Math.abs(v.re) < 1e-14 * Math.max(1, Math.abs(v.im)) && im !== 0 ? 0 : v.re
  if (im === 0) return T(f(re))
  if (o.cplx === 'exp') {
    const r = Math.hypot(re, im), th = Math.atan2(im, re)
    const thN = recognize(th / Math.PI) ? mulN(recognize(th / Math.PI)!, sym('π')) : T(f(th))
    const e: Node = { t: 'bin', op: '^', a: sym('e'), b: mulN(thN.t === 'neg' ? thN : thN, sym('i')) }
    return r === 1 ? e : mulN(T(f(r)), e)
  }
  const imAbs = T(f(Math.abs(im)))
  return complexNode(re === 0 ? null : T(f(re)), imAbs, im < 0)
}

function exactExpNode(v: Num): Node | null {
  if (!v.ex) return null
  const r = Math.hypot(v.re, v.im), th = Math.atan2(v.im, v.re)
  if (Math.abs(v.im) < 1e-14 * Math.max(1, Math.abs(v.re))) return null
  const rN = recognize(r), tN = recognize(th / Math.PI)
  if (!rN || !tN) return null
  const thetaN: Node = (() => {
    const neg = tN.t === 'neg', a = neg ? tN.a : tN
    let n: Node = a.t === 'bin' && a.op === '/' ? divN(a.a.t === 'num' && a.a.s === '1' ? sym('π') : mulN(a.a, sym('π')), a.b) : a.t === 'num' && a.s === '1' ? sym('π') : mulN(a, sym('π'))
    n = mulN(n, sym('i'))
    return neg ? negN(n) : n
  })()
  const e: Node = { t: 'bin', op: '^', a: sym('e'), b: thetaN }
  return rN.t === 'num' && rN.s === '1' ? e : mulN(rN, e)
}

export interface Display { exact: Node | null; approx: Node; equal: boolean; text: string }

function nodeText(n: Node): string {
  switch (n.t) {
    case 'num': return n.s
    case 'sym': return n.name
    case 'neg': return '-' + nodeText(n.a)
    case 'bin': return nodeText(n.a) + (n.op === '*' ? (n.imp ? '' : '×') : n.op) + nodeText(n.b)
    case 'call': return n.name + '(' + n.args.map(nodeText).join(',') + ')'
    case 'paren': return '(' + nodeText(n.a) + ')'
    case 'list': return '{' + n.items.map(nodeText).join(',') + '}'
    default: return ''
  }
}
export { nodeText }

function factorNode(v: Num): Node | null {
  if (v.ex !== 2 || v.qi || v.q!.d !== 1n) return null
  let n = v.q!.n
  if (n === 0n || n === 1n || n === -1n) return T(n.toString())
  const neg = n < 0n; if (neg) n = -n
  if (n > 10n ** 15n) return null
  const parts: Node[] = []
  for (let p = 2n; p * p <= n; p += p === 2n ? 1n : 2n) {
    let e = 0
    while (n % p === 0n) { n /= p; e++ }
    if (e) parts.push(e === 1 ? T(p.toString()) : { t: 'bin', op: '^', a: T(p.toString()), b: T(String(e)) })
  }
  if (n > 1n) parts.push(T(n.toString()))
  let node = parts.reduce((a, b) => ({ t: 'bin', op: '*', a, b }) as Node)
  if (neg) node = negN(node)
  return node
}

export function displayNum(v: Num, o: FmtOpts, factor = false): Display {
  const approx = approxNode(v, o)
  let exact: Node | null = factor ? factorNode(v) : null
  if (!exact) exact = o.cplx === 'exp' ? exactExpNode(v) ?? exactNode(v) : exactNode(v)
  const at = nodeText(approx)
  const et = exact ? nodeText(exact) : null
  if (!exact || et === at) return { exact: null, approx, equal: true, text: at }
  // égalité stricte si la valeur décimale est exacte (ex. 1/4 = 0.25)
  const equal = v.ex === 2 && !v.qi && isExactDecimal(v.q!, o.digits)
  return { exact, approx, equal, text: at }
}
function isExactDecimal(q: Rat, digits: number) {
  let d = q.d
  while (d % 2n === 0n) d /= 2n
  while (d % 5n === 0n) d /= 5n
  if (d !== 1n) return false
  const s = (Number(q.n) / Number(q.d)).toPrecision(digits)
  return Number(s) === Number(q.n) / Number(q.d) && (q.n.toString().length <= digits)
}

export function displayVal(v: Val, o: FmtOpts, factor = false): Display {
  if (v.k === 'n') return displayNum(v, o, factor)
  if (v.k === 'l') {
    const ex = v.v.map((x) => exactNode(x))
    const ap = v.v.map((x) => approxNode(x, o))
    const approx: Node = { t: 'list', items: ap }
    const exactList: Node | null = ex.every((x) => x) && ex.some((x, i) => nodeText(x!) !== nodeText(ap[i])) ? { t: 'list', items: ex as Node[] } : null
    return { exact: exactList, approx, equal: false, text: nodeText(approx) }
  }
  const rows: Node[][] = []
  const rowsEx: Node[][] = []
  let allEx = true, differs = false
  for (let i = 0; i < v.r; i++) {
    rows.push([]); rowsEx.push([])
    for (let j = 0; j < v.c; j++) {
      const x = v.v[i * v.c + j]
      const a = approxNode(x, o), e = exactNode(x)
      rows[i].push(a); if (e) { rowsEx[i].push(e); if (nodeText(e) !== nodeText(a)) differs = true } else allEx = false
    }
  }
  return { exact: allEx && differs ? { t: 'mat', rows: rowsEx } : null, approx: { t: 'mat', rows }, equal: false, text: '' }
}

export function errorText(e: unknown): string {
  if (e instanceof MathErr) return e.message
  return 'Erreur mathématique'
}
