// Évaluation d'un arbre syntaxique, avec suivi de l'exactitude.
import type { Node } from './parser'
import { parse, usesImaginary, SyntaxErr, type ParseOpts } from './parser'
import * as Q from './rational'
import {
  C, type Cx, cadd, csub, cmul, cdiv, cneg, cabs, carg, cconj, cexp, cln, csqrt, cpow,
  csin, ccos, ctan, casin, cacos, catan, csinh, ccosh, ctanh, casinh, cacosh, catanh,
} from './complex'
import * as S from './special'

// ex : 0 = approché, 1 = exact algébrique (à reconnaître), 2 = rationnel exact (q / qi)
export interface Num { k: 'n'; re: number; im: number; ex: 0 | 1 | 2; q?: Q.Rat; qi?: Q.Rat }
export interface List { k: 'l'; v: Num[] }
export interface Mat { k: 'm'; r: number; c: number; v: Num[] }
export type Val = Num | List | Mat

export class MathErr extends Error {
  constructor(public kind: 'math' | 'undef' | 'nonreal' | 'dim' | 'syntax' | 'arg' = 'math', m?: string) {
    super(m ?? ({ math: 'Erreur mathématique', undef: 'indéfini', nonreal: 'non réel', dim: 'Erreur de dimension', syntax: 'Erreur de syntaxe', arg: "Nombre d'arguments" } as const)[kind])
  }
}

export type AngleUnit = 'rad' | 'deg' | 'grad'
export interface Ctx {
  angle: AngleUnit
  cplx: 'real' | 'alg' | 'exp'
  vars: Record<string, Val>
  funcs?: Record<string, (args: Val[], ctx: Ctx) => Val>
  local?: Record<string, Val>
  strictReal?: boolean
  depth?: number
}

// ---------- constructeurs ----------
export const num = (re: number, im = 0, ex: 0 | 1 = 0): Num => ({ k: 'n', re, im, ex })
export const fromRat = (q: Q.Rat, qi?: Q.Rat): Num => ({
  k: 'n', re: Q.rnum(q), im: qi ? Q.rnum(qi) : 0, ex: 2, q, qi: qi && !Q.risZero(qi) ? qi : undefined,
})
export const fromInt = (n: number | bigint) => fromRat(Q.rat(BigInt(n)))
const isNum = (v: Val): v is Num => v.k === 'n'
const cx = (n: Num): Cx => C(n.re, n.im)
const real = (n: Num) => n.im === 0

function asNum(v: Val): Num {
  if (v.k !== 'n') throw new MathErr('dim')
  return v
}
function asReal(v: Val): number {
  const n = asNum(v)
  if (Math.abs(n.im) > 1e-12 * Math.max(1, Math.abs(n.re))) throw new MathErr('math')
  return n.re
}
function asInt(v: Val): number {
  const x = asReal(v)
  if (!Number.isInteger(x)) {
    if (Math.abs(x - Math.round(x)) < 1e-9) return Math.round(x)
    throw new MathErr('math')
  }
  return x
}
function mk(z: Cx, ex: 0 | 1): Num {
  return { k: 'n', re: z.re, im: z.im, ex }
}
const minEx = (a: Num, b: Num): 0 | 1 => (a.ex && b.ex ? 1 : 0)

// ---------- arithmétique de base ----------
export function add(a: Val, b: Val): Val {
  if (a.k === 'n' && b.k === 'n') {
    if (a.ex === 2 && b.ex === 2) return fromRat(Q.radd(a.q!, b.q!), (a.qi || b.qi) ? Q.radd(a.qi ?? Q.R0, b.qi ?? Q.R0) : undefined)
    return mk(cadd(cx(a), cx(b)), minEx(a, b))
  }
  return broadcast(a, b, add, 'add')
}
export function sub(a: Val, b: Val): Val {
  if (a.k === 'n' && b.k === 'n') {
    if (a.ex === 2 && b.ex === 2) return fromRat(Q.rsub(a.q!, b.q!), (a.qi || b.qi) ? Q.rsub(a.qi ?? Q.R0, b.qi ?? Q.R0) : undefined)
    return mk(csub(cx(a), cx(b)), minEx(a, b))
  }
  return broadcast(a, b, sub, 'add')
}
export function mul(a: Val, b: Val): Val {
  if (a.k === 'n' && b.k === 'n') {
    if (a.ex === 2 && b.ex === 2) {
      const ar = a.q!, ai = a.qi ?? Q.R0, br = b.q!, bi = b.qi ?? Q.R0
      return fromRat(Q.rsub(Q.rmul(ar, br), Q.rmul(ai, bi)), Q.radd(Q.rmul(ar, bi), Q.rmul(ai, br)))
    }
    return mk(cmul(cx(a), cx(b)), minEx(a, b))
  }
  if (a.k === 'm' && b.k === 'm') return matMul(a, b)
  return broadcast(a, b, mul, 'mul')
}
export function div(a: Val, b: Val): Val {
  if (a.k === 'n' && b.k === 'n') {
    if (b.re === 0 && b.im === 0) throw new MathErr('undef')
    if (a.ex === 2 && b.ex === 2) {
      const ar = a.q!, ai = a.qi ?? Q.R0, br = b.q!, bi = b.qi ?? Q.R0
      const den = Q.radd(Q.rmul(br, br), Q.rmul(bi, bi))
      const re = Q.rdiv(Q.radd(Q.rmul(ar, br), Q.rmul(ai, bi)), den)
      const im = Q.rdiv(Q.rsub(Q.rmul(ai, br), Q.rmul(ar, bi)), den)
      return fromRat(re, im)
    }
    return mk(cdiv(cx(a), cx(b)), minEx(a, b))
  }
  if (b.k === 'm') {
    if (a.k === 'n') return mul(a, matInverse(b))
    return matMul(a as Mat, matInverse(b))
  }
  return broadcast(a, b, div, 'div')
}
export function neg(a: Val): Val {
  if (a.k === 'n') return a.ex === 2 ? fromRat(Q.rneg(a.q!), a.qi ? Q.rneg(a.qi) : undefined) : mk(cneg(cx(a)), a.ex as 0 | 1)
  if (a.k === 'l') return { k: 'l', v: a.v.map((x) => neg(x) as Num) }
  return { ...a, v: a.v.map((x) => neg(x) as Num) }
}
function broadcast(a: Val, b: Val, f: (x: Val, y: Val) => Val, kind: 'add' | 'mul' | 'div'): Val {
  if (a.k === 'l' && b.k === 'l') {
    if (a.v.length !== b.v.length) throw new MathErr('dim')
    return { k: 'l', v: a.v.map((x, i) => f(x, b.v[i]) as Num) }
  }
  if (a.k === 'l' && b.k === 'n') return { k: 'l', v: a.v.map((x) => f(x, b) as Num) }
  if (a.k === 'n' && b.k === 'l') return { k: 'l', v: b.v.map((y) => f(a, y) as Num) }
  if (a.k === 'm' && b.k === 'm') {
    if (kind !== 'add' || a.r !== b.r || a.c !== b.c) throw new MathErr('dim')
    return { k: 'm', r: a.r, c: a.c, v: a.v.map((x, i) => f(x, b.v[i]) as Num) }
  }
  if (a.k === 'm' && b.k === 'n' && kind !== 'add') return { ...a, v: a.v.map((x) => f(x, b) as Num) }
  if (a.k === 'n' && b.k === 'm' && kind === 'mul') return { ...b, v: b.v.map((y) => f(a, y) as Num) }
  throw new MathErr('dim')
}

export function pow(a: Val, b: Val, ctx: Ctx): Val {
  if (a.k === 'm') {
    const n = asInt(b)
    if (a.r !== a.c) throw new MathErr('dim')
    let res = identity(a.r), base: Mat = n < 0 ? matInverse(a) : a
    let e = Math.abs(n)
    while (e) { if (e & 1) res = matMul(res, base); base = matMul(base, base); e >>= 1 }
    return res
  }
  if (a.k === 'l' || b.k === 'l') {
    if (a.k === 'l' && b.k === 'l') { if (a.v.length !== b.v.length) throw new MathErr('dim'); return { k: 'l', v: a.v.map((x, i) => pow(x, b.v[i], ctx) as Num) } }
    if (a.k === 'l') return { k: 'l', v: a.v.map((x) => pow(x, b, ctx) as Num) }
    return { k: 'l', v: (b as List).v.map((y) => pow(a, y, ctx) as Num) }
  }
  if (b.k !== 'n') throw new MathErr('dim')
  // exact rationnel ^ entier
  if (a.ex === 2 && b.ex === 2 && !a.qi && !b.qi && Q.risInt(b.q!) && !a.qi) {
    const e = b.q!.n
    if (Q.risZero(a.q!) && e <= 0n) throw new MathErr('undef')
    try { return fromRat(Q.rpow(a.q!, e)) } catch { /* trop grand : approché */ }
  }
  if (a.ex === 2 && b.ex === 2 && a.qi && !b.qi && Q.risInt(b.q!) && Q.bitlen(b.q!.n) < 8) {
    let e = Number(b.q!.n), res: Val = fromInt(1), base: Val = a
    const inv = e < 0; e = Math.abs(e)
    while (e) { if (e & 1) res = mul(res, base); base = mul(base, base); e >>= 1 }
    return inv ? div(fromInt(1), res) : res
  }
  if (a.re === 0 && a.im === 0) {
    if (b.re > 0) return fromInt(0)
    throw new MathErr('undef')
  }
  const ex: 0 | 1 = a.ex && b.ex && b.im === 0 && (b.ex === 2 ? b.q!.d <= 12n : Number.isInteger(b.re * 2)) ? 1 : 0
  if (real(a) && real(b)) {
    if (a.re < 0 && !Number.isInteger(b.re)) {
      // racine impaire d'un négatif : réelle en mode réel
      const r = b.ex === 2 ? b.q! : null
      if (ctx.cplx === 'real' && r && r.d % 2n === 1n) {
        const m = Math.pow(-a.re, b.re)
        return mk(C(r.n % 2n === 0n ? m : -m), ex)
      }
      if (ctx.strictReal) throw new MathErr('nonreal')
      return mk(cpow(cx(a), cx(b)), ex)
    }
    return mk(C(Math.pow(a.re, b.re)), ex)
  }
  return mk(cpow(cx(a), cx(b)), ex)
}

// ---------- matrices ----------
function identity(n: number): Mat {
  const v: Num[] = []
  for (let i = 0; i < n; i++) for (let j = 0; j < n; j++) v.push(fromInt(i === j ? 1 : 0))
  return { k: 'm', r: n, c: n, v }
}
function matMul(a: Mat, b: Mat): Mat {
  if (a.c !== b.r) throw new MathErr('dim')
  const v: Num[] = []
  for (let i = 0; i < a.r; i++) for (let j = 0; j < b.c; j++) {
    let s: Val = fromInt(0)
    for (let k = 0; k < a.c; k++) s = add(s, mul(a.v[i * a.c + k], b.v[k * b.c + j]))
    v.push(s as Num)
  }
  return { k: 'm', r: a.r, c: b.c, v }
}
function rowEchelon(m: Mat, reduced: boolean): { m: Mat; det: Val } {
  const r = m.r, c = m.c
  const a = m.v.slice()
  let det: Val = fromInt(1)
  let row = 0
  for (let col = 0; col < c && row < r; col++) {
    let piv = -1, best = 0
    for (let i = row; i < r; i++) { const x = cabs(cx(a[i * c + col])); if (x > best + 1e-14) { best = x; piv = i } }
    if (piv < 0 || best < 1e-13) { if (col < r) det = fromInt(0); continue }
    if (piv !== row) {
      for (let j = 0; j < c; j++) { const t = a[row * c + j]; a[row * c + j] = a[piv * c + j]; a[piv * c + j] = t }
      det = neg(det)
    }
    const p = a[row * c + col]
    det = mul(det, p)
    for (let j = 0; j < c; j++) a[row * c + j] = div(a[row * c + j], p) as Num
    for (let i = reduced ? 0 : row + 1; i < r; i++) {
      if (i === row) continue
      const f = a[i * c + col]
      if (f.re === 0 && f.im === 0) continue
      for (let j = 0; j < c; j++) a[i * c + j] = sub(a[i * c + j], mul(f, a[row * c + j])) as Num
    }
    row++
  }
  if (row < Math.min(r, c)) det = fromInt(0)
  return { m: { k: 'm', r, c, v: a }, det }
}
function matInverse(m: Mat): Mat {
  if (m.r !== m.c) throw new MathErr('dim')
  const n = m.r
  const aug: Num[] = []
  for (let i = 0; i < n; i++) {
    for (let j = 0; j < n; j++) aug.push(m.v[i * n + j])
    for (let j = 0; j < n; j++) aug.push(fromInt(i === j ? 1 : 0))
  }
  const { m: e } = rowEchelon({ k: 'm', r: n, c: 2 * n, v: aug }, true)
  const v: Num[] = []
  for (let i = 0; i < n; i++) {
    const d = e.v[i * 2 * n + i]
    if (Math.abs(d.re - 1) > 1e-9 || Math.abs(d.im) > 1e-9) throw new MathErr('undef')
    for (let j = 0; j < n; j++) v.push(e.v[i * 2 * n + n + j])
  }
  return { k: 'm', r: n, c: n, v }
}

// ---------- évaluation ----------
const ANGLE: Record<AngleUnit, number> = { rad: 1, deg: Math.PI / 180, grad: Math.PI / 200 }

function trigExact(x: Num, ctx: Ctx): 0 | 1 {
  if (!x.ex || x.im !== 0) return 0
  const t = (x.re * ANGLE[ctx.angle]) / Math.PI * 12
  return Math.abs(t - Math.round(t)) < 1e-9 ? 1 : 0
}
function clean(x: number) { return Math.abs(x) < 1e-15 ? 0 : x }

function mapNum(v: Val, f: (n: Num) => Num): Val {
  if (v.k === 'n') return f(v)
  if (v.k === 'l') return { k: 'l', v: v.v.map(f) }
  return { ...v, v: v.v.map(f) }
}

function realGuard(z: Cx, inputReal: boolean, ctx: Ctx): Cx {
  if (ctx.strictReal && inputReal && Math.abs(z.im) > 1e-13 * Math.max(1, Math.abs(z.re))) throw new MathErr('nonreal')
  return z
}

function unaryFn(name: string, a: Num, ctx: Ctx): Num {
  const z = cx(a), r = real(a), k = ANGLE[ctx.angle]
  switch (name) {
    case 'sin': case 'cos': case 'tan': {
      const arg = cmul(z, C(k))
      const ex = trigExact(a, ctx)
      if (r) {
        const t = (a.re * k) / Math.PI
        if (ex) {
          const tt = ((Math.round(t * 12) % 24) + 24) % 24 // multiples de π/12
          if (name === 'tan' && (tt === 6 || tt === 18)) throw new MathErr('undef')
          if (name === 'sin' && (tt === 0 || tt === 12)) return fromInt(0)
          if (name === 'cos' && (tt === 6 || tt === 18)) return fromInt(0)
          if (name === 'tan' && (tt === 0 || tt === 12)) return fromInt(0)
        }
        const f = name === 'sin' ? Math.sin : name === 'cos' ? Math.cos : Math.tan
        return mk(C(clean(f(arg.re))), ex)
      }
      return mk(name === 'sin' ? csin(arg) : name === 'cos' ? ccos(arg) : ctan(arg), 0)
    }
    case 'cot': return div(fromInt(1), unaryFn('tan', a, ctx)) as Num
    case 'sec': return div(fromInt(1), unaryFn('cos', a, ctx)) as Num
    case 'csc': return div(fromInt(1), unaryFn('sin', a, ctx)) as Num
    case 'asin': case 'acos': case 'atan': {
      const w = realGuard(name === 'asin' ? casin(z) : name === 'acos' ? cacos(z) : catan(z), r, ctx)
      return mk(C(w.re / k, w.im / k), a.ex ? 1 : 0)
    }
    case 'sinh': return mk(csinh(z), 0)
    case 'cosh': return mk(ccosh(z), 0)
    case 'tanh': return mk(ctanh(z), 0)
    case 'asinh': return mk(casinh(z), 0)
    case 'acosh': return mk(realGuard(cacosh(z), r, ctx), 0)
    case 'atanh': return mk(realGuard(catanh(z), r, ctx), 0)
    case 'sqrt': {
      if (r && a.re < 0 && ctx.strictReal) throw new MathErr('nonreal')
      if (a.ex === 2 && !a.qi && a.q!.n >= 0n) {
        // racine exacte d'un carré parfait
        const sn = isqrt(a.q!.n), sd = isqrt(a.q!.d)
        if (sn !== null && sd !== null) return fromRat(Q.rat(sn, sd))
      }
      return mk(csqrt(z), a.ex ? 1 : 0)
    }
    case 'exp': {
      if (a.ex === 2 && Q.risZero(a.q!) && !a.qi) return fromInt(1)
      return mk(cexp(z), 0)
    }
    case 'ln': {
      if (a.re === 0 && a.im === 0) throw new MathErr('undef')
      if (a.ex === 2 && !a.qi && a.q!.n === 1n && a.q!.d === 1n) return fromInt(0)
      return mk(realGuard(cln(z), r, ctx), 0)
    }
    case 'abs': {
      if (a.ex === 2 && !a.qi) return fromRat(a.q!.n < 0n ? Q.rneg(a.q!) : a.q!)
      return mk(C(cabs(z)), a.ex ? 1 : 0)
    }
    case 'arg': return mk(C(carg(z) / k), 0)
    case 're': return a.ex === 2 ? fromRat(a.q!) : mk(C(a.re), a.ex as 0 | 1)
    case 'im': return a.ex === 2 ? fromRat(a.qi ?? Q.R0) : mk(C(a.im), a.ex as 0 | 1)
    case 'conj': return a.ex === 2 ? fromRat(a.q!, a.qi ? Q.rneg(a.qi) : undefined) : mk(cconj(z), a.ex as 0 | 1)
    case 'floor': case 'ceil': case 'frac': case 'sign': {
      const x = asReal(a)
      if (name === 'sign') return fromInt(Math.sign(x))
      if (a.ex === 2) {
        const q = a.q!
        let fl = q.n / q.d; if (q.n < 0n && fl * q.d !== q.n) fl -= 1n
        if (name === 'floor') return fromRat(Q.rat(fl))
        if (name === 'ceil') return fromRat(Q.rat(fl * q.d === q.n ? fl : fl + 1n))
        return fromRat(Q.rsub(q, Q.rat(fl)))
      }
      const v = name === 'floor' ? Math.floor(x + 1e-12 * Math.abs(x)) : name === 'ceil' ? Math.ceil(x - 1e-12 * Math.abs(x)) : x - Math.floor(x)
      return name === 'frac' ? mk(C(v), 0) : fromInt(v)
    }
    case 'gamma': return mk(C(S.gamma(asReal(a))), 0)
    case 'erf': return mk(C(S.erf(asReal(a))), 0)
    case 'deg': return mk(C(a.re * 180 / Math.PI), a.ex ? 1 : 0)
    case 'rad': return mk(C(a.re * Math.PI / 180), a.ex ? 1 : 0)
  }
  throw new MathErr('math')
}
function isqrt(n: bigint): bigint | null {
  if (n < 0n) return null
  if (n < 2n) return n
  let x = BigInt(Math.floor(Math.sqrt(Number(n))))
  for (let i = 0; i < 100; i++) { const y = (x + n / x) / 2n; if (y >= x && x * x <= n) break; x = y }
  while (x * x > n) x--
  while ((x + 1n) * (x + 1n) <= n) x++
  return x * x === n ? x : null
}

function factorial(a: Num): Num {
  const x = asReal(a)
  if (Number.isInteger(x) && x >= 0) {
    if (x <= 300) { let r = 1n; for (let i = 2n; i <= BigInt(x); i++) r *= i; return fromRat(Q.rat(r)) }
    return mk(C(Infinity), 0)
  }
  if (Number.isInteger(x) && x < 0) throw new MathErr('undef')
  return mk(C(S.gamma(x + 1)), 0)
}

function listOf(v: Val): Num[] {
  if (v.k === 'l') return v.v
  if (v.k === 'n') return [v]
  return v.v
}
function sortedReals(v: Val) { return listOf(v).map((n) => asReal(n)).sort((a, b) => a - b) }

let rngState = (Date.now() ^ 0x5f3759df) >>> 0
export function random() {
  // xorshift32
  rngState ^= rngState << 13; rngState >>>= 0
  rngState ^= rngState >>> 17
  rngState ^= rngState << 5; rngState >>>= 0
  return rngState / 4294967296
}

// Évalue un nœud en liant une variable locale (dérivée, intégrale, somme…)
function withLocal(node: Node, name: string, ctx: Ctx) {
  return (x: Val): Val => evaluate(node, { ...ctx, local: { ...(ctx.local ?? {}), [name]: x } })
}
function realFn(node: Node, name: string, ctx: Ctx) {
  const f = withLocal(node, name, ctx)
  return (x: number) => {
    try { const v = f(num(x)); return v.k === 'n' && Math.abs(v.im) < 1e-12 ? v.re : NaN } catch { return NaN }
  }
}

export function derivative(f: (x: number) => number, a: number, order = 1): number {
  if (order === 2) {
    const h = 1e-4 * Math.max(1, Math.abs(a))
    return (f(a + h) - 2 * f(a) + f(a - h)) / (h * h)
  }
  let h = 1e-2 * Math.max(1, Math.abs(a))
  const D = (hh: number) => (f(a + hh) - f(a - hh)) / (2 * hh)
  // extrapolation de Richardson
  const T: number[][] = []
  for (let i = 0; i < 5; i++) {
    T[i] = [D(h)]
    for (let j = 1; j <= i; j++) T[i][j] = T[i][j - 1] + (T[i][j - 1] - T[i - 1][j - 1]) / (4 ** j - 1)
    h /= 2
  }
  const r = T[4][4]
  return Math.abs(r) < 1e-11 ? 0 : r
}

export function integrate(f: (x: number) => number, a: number, b: number): number {
  if (a === b) return 0
  if (!isFinite(a) || !isFinite(b)) {
    // changement de variable x = t/(1-t²)
    const g = (t: number) => { const d = 1 - t * t; return f(t / d) * (1 + t * t) / (d * d) }
    const ta = a === -Infinity ? -1 : a === Infinity ? 1 : (2 * a) / (1 + Math.sqrt(1 + 4 * a * a))
    const tb = b === Infinity ? 1 : b === -Infinity ? -1 : (2 * b) / (1 + Math.sqrt(1 + 4 * b * b))
    const e = 1e-9
    return integrate((t) => g(t), Math.max(-1 + e, Math.min(1 - e, ta)), Math.max(-1 + e, Math.min(1 - e, tb)))
  }
  // Gauss-Kronrod adaptatif (7-15)
  const xk = [0.991455371120813, 0.949107912342759, 0.864864423359769, 0.741531185599394, 0.586087235467691, 0.405845151377397, 0.207784955007898, 0]
  const wk = [0.022935322010529, 0.063092092629979, 0.104790010322250, 0.140653259715525, 0.169004726639267, 0.190350578064785, 0.204432940075298, 0.209482141084728]
  const wg = [0.129484966168870, 0.279705391489277, 0.381830050505119, 0.417959183673469]
  function gk(lo: number, hi: number): [number, number] {
    const c = (lo + hi) / 2, h = (hi - lo) / 2
    let k = wk[7] * f(c), g = wg[3] * f(c)
    for (let i = 0; i < 7; i++) {
      const fx = f(c - h * xk[i]) + f(c + h * xk[i])
      k += wk[i] * fx
      if (i % 2 === 1) g += wg[(i - 1) / 2] * fx
    }
    return [k * h, Math.abs((k - g) * h)]
  }
  let total = 0, budget = 2000
  const stack: [number, number, number][] = [[a, b, 0]]
  while (stack.length) {
    const [lo, hi, d] = stack.pop()!
    const [v, err] = gk(lo, hi)
    if ((err < 1e-11 * Math.max(1, Math.abs(v)) || d > 40 || --budget < 0) || !isFinite(v)) total += v
    else { const m = (lo + hi) / 2; stack.push([lo, m, d + 1], [m, hi, d + 1]) }
  }
  return total
}

function callFn(name: string, argNodes: Node[], ctx: Ctx): Val {
  const ev = (n: Node) => evaluate(n, ctx)
  const user = ctx.funcs?.[name]
  if (user) return user(argNodes.map(ev), ctx)
  const n = argNodes.length
  const need = (...ok: number[]) => { if (!ok.includes(n)) throw new MathErr('arg') }
  const varName = (nd: Node) => { if (nd.t !== 'sym') throw new MathErr('syntax'); return nd.name }

  switch (name) {
    case 'diff': {
      need(3, 4)
      const v = varName(argNodes[1])
      const a = asReal(ev(argNodes[2]))
      const order = n === 4 ? asInt(ev(argNodes[3])) : 1
      if (order !== 1 && order !== 2) throw new MathErr('math')
      const d = derivative(realFn(argNodes[0], v, ctx), a, order)
      if (!isFinite(d)) throw new MathErr('undef')
      return num(d)
    }
    case 'int': {
      need(4)
      const v = varName(argNodes[1])
      const a = asReal(ev(argNodes[2])), b = asReal(ev(argNodes[3]))
      const r = integrate(realFn(argNodes[0], v, ctx), a, b)
      if (!isFinite(r)) throw new MathErr('undef')
      return num(Math.abs(r) < 1e-13 ? 0 : r)
    }
    case 'sum': case 'product': {
      if (n === 1) {
        const l = listOf(ev(argNodes[0]))
        let acc: Val = fromInt(name === 'sum' ? 0 : 1)
        for (const x of l) acc = name === 'sum' ? add(acc, x) : mul(acc, x)
        return acc
      }
      need(4)
      const v = varName(argNodes[1])
      const a = asInt(ev(argNodes[2])), b = asInt(ev(argNodes[3]))
      if (b - a > 1e6) throw new MathErr('math')
      const f = withLocal(argNodes[0], v, ctx)
      let acc: Val = fromInt(name === 'sum' ? 0 : 1)
      for (let k = a; k <= b; k++) acc = name === 'sum' ? add(acc, f(fromInt(k))) : mul(acc, f(fromInt(k)))
      return acc
    }
  }

  const args = argNodes.map(ev)
  const A = args[0]
  switch (name) {
    case 'sqrt': case 'exp': case 'ln': case 'sin': case 'cos': case 'tan': case 'asin': case 'acos': case 'atan':
    case 'sinh': case 'cosh': case 'tanh': case 'asinh': case 'acosh': case 'atanh': case 'abs': case 'arg': case 're':
    case 'im': case 'conj': case 'floor': case 'ceil': case 'frac': case 'sign': case 'cot': case 'sec': case 'csc':
    case 'gamma': case 'erf': case 'deg': case 'rad':
      need(1)
      if (name === 'abs' && A.k === 'm') return num(Math.sqrt(A.v.reduce((s, x) => s + x.re ** 2 + x.im ** 2, 0)))
      return mapNum(A, (x) => unaryFn(name, x, ctx))
    case 'log': {
      need(1, 2)
      const base = n === 2 ? asNum(args[1]) : fromInt(10)
      return mapNum(A, (x) => {
        if (x.re === 0 && x.im === 0) throw new MathErr('undef')
        // log exact d'une puissance entière
        if (x.ex === 2 && !x.qi && base.ex === 2 && !base.qi && x.q!.n > 0n) {
          const lb = Math.log(Q.rnum(base.q!)), lx = Math.log(Q.rnum(x.q!))
          const r = lx / lb, rr = Math.round(r)
          if (Math.abs(r - rr) < 1e-12 && rr !== 0) {
            try { const p = Q.rpow(base.q!, BigInt(rr)); if (Q.rcmp(p, x.q!) === 0) return fromInt(rr) } catch { /* */ }
          }
          if (x.q!.n === 1n && x.q!.d === 1n) return fromInt(0)
        }
        const w = realGuard(cdiv(cln(cx(x)), cln(cx(base))), real(x) && real(base), ctx)
        return mk(w, 0)
      })
    }
    case 'root': {
      need(2)
      return pow(A, div(fromInt(1), args[1]), ctx)
    }
    case 'binomial': case 'permute': {
      need(2)
      const nn = asInt(A), kk = asInt(args[1])
      if (kk < 0 || nn < 0) throw new MathErr('math')
      if (kk > nn) return fromInt(0)
      let r = 1n
      if (name === 'permute') { for (let i = 0; i < kk; i++) r *= BigInt(nn - i); return fromRat(Q.rat(r)) }
      const k2 = Math.min(kk, nn - kk)
      let num_ = 1n, den = 1n
      for (let i = 0; i < k2; i++) { num_ *= BigInt(nn - i); den *= BigInt(i + 1) }
      return fromRat(Q.rat(num_ / den))
    }
    case 'gcd': case 'lcm': {
      const l = args.length === 1 ? listOf(A) : (args as Num[])
      if (l.length < 2) throw new MathErr('arg')
      let g = BigInt(asInt(l[0]))
      for (let i = 1; i < l.length; i++) {
        const b = BigInt(asInt(l[i]))
        g = name === 'gcd' ? Q.gcd(g, b) : (g === 0n || b === 0n ? 0n : (g * b < 0n ? -(g * b) : g * b) / Q.gcd(g, b))
      }
      return fromRat(Q.rat(g))
    }
    case 'rem': case 'quo': {
      need(2)
      const a = BigInt(asInt(A)), b = BigInt(asInt(args[1]))
      if (b === 0n) throw new MathErr('undef')
      let q = a / b, r = a % b
      if (r < 0n) { r += b < 0n ? -b : b; q = (a - r) / b }
      return fromRat(Q.rat(name === 'rem' ? r : q))
    }
    case 'round': {
      need(1, 2)
      const d = n === 2 ? asInt(args[1]) : 0
      return mapNum(A, (x) => {
        const v = asReal(x)
        if (d <= 0) {
          const f = 10 ** -d
          return fromInt(Math.sign(v) * Math.round(Math.abs(v) / f + 1e-9) * f)
        }
        const s = (Math.sign(v) * (Math.round(Math.abs(v) * 10 ** Math.min(d, 15) + 1e-7) / 10 ** Math.min(d, 15))).toFixed(Math.min(d, 15))
        const q = Q.ratFromDecimal(s.replace('-', ''))
        if (!q) return num(Number(s))
        return s.startsWith('-') ? (neg(fromRat(q)) as Num) : fromRat(q)
      })
    }
    case 'random': need(0); return num(random())
    case 'randint': {
      need(2)
      const a = asInt(A), b = asInt(args[1])
      if (b < a) throw new MathErr('math')
      return fromInt(a + Math.floor(random() * (b - a + 1)))
    }
    case 'min': case 'max': {
      const l = args.length === 1 ? listOf(A) : (args as Num[])
      if (!l.length) throw new MathErr('undef')
      let best = l[0]
      for (const x of l) if (name === 'min' ? asReal(x) < asReal(best) : asReal(x) > asReal(best)) best = x
      return best
    }
    case 'mean': { const l = listOf(A); if (!l.length) throw new MathErr('undef'); let s: Val = fromInt(0); for (const x of l) s = add(s, x); return div(s, fromInt(l.length)) }
    case 'median': {
      const l = sortedReals(A); if (!l.length) throw new MathErr('undef')
      const m = l.length >> 1
      return num(l.length % 2 ? l[m] : (l[m - 1] + l[m]) / 2, 0, 1)
    }
    case 'var': case 'stddev': case 'samplestddev': {
      const l = listOf(A).map((x) => asReal(x)); const N = l.length
      if (!N || (name === 'samplestddev' && N < 2)) throw new MathErr('undef')
      const m = l.reduce((s, x) => s + x, 0) / N
      const ss = l.reduce((s, x) => s + (x - m) ** 2, 0)
      if (name === 'var') return num(ss / N)
      return num(Math.sqrt(ss / (name === 'stddev' ? N : N - 1)))
    }
    case 'sort': return { k: 'l', v: listOf(A).slice().sort((a, b) => asReal(a) - asReal(b)) }
    case 'dim': {
      if (A.k === 'l') return fromInt(A.v.length)
      if (A.k === 'm') return { k: 'm', r: 1, c: 2, v: [fromInt(A.r), fromInt(A.c)] }
      return fromInt(1)
    }
    case 'factor': {
      need(1)
      return A // l'affichage se charge de la décomposition
    }
    case 'normcdf': { const x = asReal(A), m = n > 1 ? asReal(args[1]) : 0, s = n > 2 ? asReal(args[2]) : 1; if (s <= 0) throw new MathErr('math'); return num(S.normCdf(x, m, s)) }
    case 'normcdfrange': { need(2, 4); const a = asReal(A), b = asReal(args[1]), m = n > 2 ? asReal(args[2]) : 0, s = n > 3 ? asReal(args[3]) : 1; if (s <= 0) throw new MathErr('math'); return num(S.normCdf(b, m, s) - S.normCdf(a, m, s)) }
    case 'normpdf': { const x = asReal(A), m = n > 1 ? asReal(args[1]) : 0, s = n > 2 ? asReal(args[2]) : 1; if (s <= 0) throw new MathErr('math'); return num(S.normPdf(x, m, s)) }
    case 'invnorm': { const p = asReal(A), m = n > 1 ? asReal(args[1]) : 0, s = n > 2 ? asReal(args[2]) : 1; if (p <= 0 || p >= 1 || s <= 0) throw new MathErr('math'); return num(S.invNorm(p, m, s)) }
    case 'binompdf': { need(3); return num(S.binomPdf(asReal(A), asInt(args[1]), asReal(args[2]))) }
    case 'binomcdf': { need(3); return num(S.binomCdf(asReal(A), asInt(args[1]), asReal(args[2]))) }
    case 'invbinom': { need(3); const p = asReal(A), nn = asInt(args[1]), pp = asReal(args[2]); return fromInt(S.invDiscrete((k) => S.binomCdf(k, nn, pp), p, 0, nn)) }
    case 'poissonpdf': { need(2); return num(S.poissonPdf(asReal(A), asReal(args[1]))) }
    case 'poissoncdf': { need(2); return num(S.poissonCdf(asReal(A), asReal(args[1]))) }
    case 'geompdf': { need(2); return num(S.geomPdf(asReal(A), asReal(args[1]))) }
    case 'geomcdf': { need(2); return num(S.geomCdf(asReal(A), asReal(args[1]))) }
    case 'det': { need(1); if (A.k !== 'm' || A.r !== A.c) throw new MathErr('dim'); return rowEchelon(A, false).det }
    case 'inverse': { need(1); if (A.k === 'n') return div(fromInt(1), A); if (A.k !== 'm') throw new MathErr('dim'); return matInverse(A) }
    case 'transpose': {
      need(1); if (A.k !== 'm') throw new MathErr('dim')
      const v: Num[] = []
      for (let j = 0; j < A.c; j++) for (let i = 0; i < A.r; i++) v.push(A.v[i * A.c + j])
      return { k: 'm', r: A.c, c: A.r, v }
    }
    case 'trace': { need(1); if (A.k !== 'm' || A.r !== A.c) throw new MathErr('dim'); let s: Val = fromInt(0); for (let i = 0; i < A.r; i++) s = add(s, A.v[i * A.c + i]); return s }
    case 'identity': { need(1); const k = asInt(A); if (k < 1 || k > 20) throw new MathErr('math'); return identity(k) }
    case 'ref': case 'rref': { need(1); if (A.k !== 'm') throw new MathErr('dim'); return rowEchelon(A, name === 'rref').m }
    case 'dot': { need(2); const a = listOf(A), b = listOf(args[1]); if (a.length !== b.length) throw new MathErr('dim'); let s: Val = fromInt(0); a.forEach((x, i) => { s = add(s, mul(x, b[i])) }); return s }
    case 'cross': {
      need(2); const a = listOf(A), b = listOf(args[1]); if (a.length !== 3 || b.length !== 3) throw new MathErr('dim')
      const c = [sub(mul(a[1], b[2]), mul(a[2], b[1])), sub(mul(a[2], b[0]), mul(a[0], b[2])), sub(mul(a[0], b[1]), mul(a[1], b[0]))] as Num[]
      return A.k === 'm' ? { k: 'm', r: A.r, c: A.c, v: c } : { k: 'l', v: c }
    }
    case 'norm': { need(1); return num(Math.sqrt(listOf(A).reduce((s, x) => s + x.re ** 2 + x.im ** 2, 0))) }
  }
  throw new MathErr('syntax')
}

export function evaluate(node: Node, ctx: Ctx): Val {
  const depth = (ctx.depth ?? 0) + 1
  if (depth > 200) throw new MathErr('math', 'Calcul trop complexe')
  ctx = ctx.depth === depth ? ctx : { ...ctx, depth }
  switch (node.t) {
    case 'num': {
      const q = Q.ratFromDecimal(node.s)
      if (q) return fromRat(q)
      return num(parseFloat(node.s.replace('ᴇ', 'e')))
    }
    case 'sym': {
      const local = ctx.local?.[node.name]
      if (local) return local
      switch (node.name) {
        case 'π': return num(Math.PI, 0, 1)
        case 'e': return num(Math.E, 0, 0)
        case 'i':
          if (!ctx.vars.i) return fromRat(Q.R0, Q.R1)
          break
        case '∞': case 'inf': return num(Infinity)
      }
      const v = ctx.vars[node.name]
      if (v) return v
      throw new MathErr('undef')
    }
    case 'neg': return neg(evaluate(node.a, ctx))
    case 'paren': return evaluate(node.a, ctx)
    case 'bin': {
      const a = evaluate(node.a, ctx)
      if (node.op === '^' && node.a.t === 'sym' && node.a.name === 'e' && !ctx.local?.e && !ctx.vars.e) {
        const b = evaluate(node.b, ctx)
        return mapNum(b, (x) => unaryFn('exp', x, ctx))
      }
      const b = evaluate(node.b, ctx)
      switch (node.op) {
        case '+': return add(a, b)
        case '-': return sub(a, b)
        case '*': return mul(a, b)
        case '/': return div(a, b)
        case '^': return pow(a, b, ctx)
      }
      break
    }
    case 'post': return mapNum(evaluate(node.a, ctx), factorial)
    case 'call': return callFn(node.name, node.args, ctx)
    case 'list': {
      const v = node.items.map((n) => evaluate(n, ctx))
      if (v.some((x) => x.k !== 'n')) throw new MathErr('dim')
      return { k: 'l', v: v as Num[] }
    }
    case 'mat': {
      const v: Num[] = []
      for (const row of node.rows) for (const n of row) { const x = evaluate(n, ctx); if (x.k !== 'n') throw new MathErr('dim'); v.push(x) }
      return { k: 'm', r: node.rows.length, c: node.rows[0].length, v }
    }
    case 'sto': {
      const v = evaluate(node.a, ctx)
      ctx.vars[node.name] = v
      return v
    }
    case 'rel': throw new MathErr('syntax')
  }
  throw new MathErr('syntax')
}

// Évaluation complète d'une chaîne
export function evalString(src: string, ctx: Ctx, opts: ParseOpts = {}): { node: Node; val: Val } {
  let node: Node
  try { node = parse(src, opts) } catch (e) { if (e instanceof SyntaxErr) throw new MathErr('syntax'); throw e }
  const strict = ctx.cplx === 'real' && !usesImaginary(node)
  const val = evaluate(node, { ...ctx, strictReal: strict })
  // en mode réel, un résultat complexe sans « i » saisi -> non réel
  if (strict) {
    const check = (n: Num) => { if (Math.abs(n.im) > 1e-13 * Math.max(1, Math.abs(n.re))) throw new MathErr('nonreal') }
    if (val.k === 'n') check(val); else val.v.forEach(check)
  }
  return { node, val }
}

// Évaluation rapide d'une fonction réelle f(x) pour les tracés
export function compileReal(node: Node, varName: string, ctx: Ctx): (x: number) => number {
  const c: Ctx = { ...ctx, strictReal: false }
  return (x: number) => {
    try {
      const v = evaluate(node, { ...c, local: { ...(ctx.local ?? {}), [varName]: num(x) } })
      if (v.k !== 'n') return NaN
      return Math.abs(v.im) > 1e-10 * Math.max(1, Math.abs(v.re)) ? NaN : v.re
    } catch { return NaN }
  }
}
