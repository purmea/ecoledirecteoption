// Éléments partagés entre applications : fonctions utilisateur, contexte de calcul.
import { parse, type Node } from '../math/parser'
import { evaluate, num, type Ctx, type Val, MathErr } from '../math/evaluate'
import { getSettings, makeCtx } from '../os/store'

export interface FuncDef { name: string; expr: string; active: boolean; color: string; kind?: 'f' | 'polar' | 'param'; expr2?: string }
export interface SeqDef { name: 'u' | 'v' | 'w'; type: 'explicit' | 'rec1' | 'rec2'; expr: string; u0: string; u1: string; start: number; active: boolean }

export const COLORS = ['#e8604c', '#4c55c9', '#0d9c8c', '#d9930f', '#9c3fb5', '#2f7fd6', '#c2417a', '#5a8f1f']

export function loadFuncs(): FuncDef[] {
  try { return JSON.parse(localStorage.getItem('lyra:graph:funcs') || '[]') } catch { return [] }
}
export function loadSeqs(): SeqDef[] {
  try { return JSON.parse(localStorage.getItem('lyra:seq:defs') || '[]') } catch { return [] }
}

const FUNC_NAMES = /^[fghpqrst]$/
export function isUserFunc(name: string) {
  return FUNC_NAMES.test(name) && loadFuncs().some((f) => f.name === name && f.expr) || (/^[uvw]$/.test(name) && loadSeqs().some((s) => s.name === name && s.expr))
}

const parsedCache = new Map<string, Node | null>()
export function cachedParse(src: string, opts?: Parameters<typeof parse>[1]): Node | null {
  const key = src
  if (parsedCache.has(key)) return parsedCache.get(key)!
  let n: Node | null = null
  try { n = parse(src, opts) } catch { n = null }
  if (parsedCache.size > 500) parsedCache.clear()
  parsedCache.set(key, n)
  return n
}

export const parseOpts = { isFunc: (n: string) => isUserFunc(n) }

// Fonctions utilisateur exposées au calcul (f(x), u(n)…)
export function userFuncs(): Ctx['funcs'] {
  const out: NonNullable<Ctx['funcs']> = {}
  for (const f of loadFuncs()) {
    if (!f.expr || (f.kind && f.kind !== 'f')) continue
    const node = cachedParse(f.expr, parseOpts)
    if (!node) continue
    out[f.name] = (args, ctx) => {
      if (args.length !== 1) throw new MathErr('arg')
      return evaluate(node, { ...ctx, local: { ...(ctx.local ?? {}), x: args[0] } })
    }
  }
  const seqs = loadSeqs()
  for (const s of seqs) {
    if (!s.expr) continue
    out[s.name] = (args, ctx) => {
      if (args.length !== 1) throw new MathErr('arg')
      const n = args[0]
      if (n.k !== 'n' || !Number.isInteger(n.re)) throw new MathErr('undef')
      const v = seqValue(s.name, n.re, ctx)
      return num(v)
    }
  }
  return out
}

// ---------- suites ----------
const seqMemo = new Map<string, number[]>()
let seqKey = ''
export function seqValue(name: string, n: number, ctx?: Ctx): number {
  const defs = loadSeqs()
  const key = JSON.stringify(defs) + getSettings().angle
  if (key !== seqKey) { seqMemo.clear(); seqKey = key }
  const s = defs.find((d) => d.name === name)
  if (!s || !s.expr) return NaN
  if (n < s.start || n > 1e6) return NaN
  const c: Ctx = ctx ?? makeCtx(getSettings())
  const funcs = { ...(c.funcs ?? {}) }
  for (const d of defs) {
    funcs[d.name] = (args) => {
      const k = args[0]
      if (!k || k.k !== 'n') throw new MathErr('undef')
      return num(seqValue(d.name, Math.round(k.re), c))
    }
  }
  const opts = { isFunc: (x: string) => /^[uvw]$/.test(x) || isUserFunc(x) }
  const node = cachedParse(s.expr, opts)
  if (!node) return NaN
  const ev = (nn: number, extra: Record<string, Val> = {}) => {
    try {
      const v = evaluate(node, { ...c, funcs, local: { n: num(nn), ...extra } })
      return v.k === 'n' && Math.abs(v.im) < 1e-12 ? v.re : NaN
    } catch { return NaN }
  }
  if (s.type === 'explicit') return ev(n)
  let memo = seqMemo.get(name)
  if (!memo) { memo = []; seqMemo.set(name, memo) }
  const idx = (k: number) => k - s.start
  const init = (src: string) => {
    const nd = cachedParse(src, opts)
    if (!nd) return NaN
    try { const v = evaluate(nd, { ...c, funcs }); return v.k === 'n' ? v.re : NaN } catch { return NaN }
  }
  if (memo[0] === undefined) memo[0] = init(s.u0)
  if (s.type === 'rec2' && memo[1] === undefined) memo[1] = init(s.u1)
  for (let k = memo.length; k <= idx(n); k++) {
    const prev = memo[k - 1]
    if (s.type === 'rec1') {
      // u(n+1) = f(u(n), n)
      memo[k] = evalRec(node, c, funcs, name, s.start + k - 1, [prev])
    } else {
      memo[k] = evalRec(node, c, funcs, name, s.start + k - 2, [memo[k - 2], prev])
    }
    if (!isFinite(memo[k]) && k > 5000) break
  }
  return memo[idx(n)] ?? NaN
}
function evalRec(node: Node, c: Ctx, funcs: NonNullable<Ctx['funcs']>, name: string, n: number, prev: number[]): number {
  // dans l'expression récurrente, u(n) et u(n+1) désignent les termes précédents
  const f2 = { ...funcs }
  f2[name] = (args) => {
    const a = args[0]
    if (!a || a.k !== 'n') throw new MathErr('undef')
    const k = Math.round(a.re)
    if (k === n) return num(prev[0])
    if (prev.length === 2 && k === n + 1) return num(prev[1])
    if (k < n + prev.length) return num(seqValue(name, k, c))
    throw new MathErr('undef')
  }
  try {
    const v = evaluate(node, { ...c, funcs: f2, local: { n: num(n) } })
    return v.k === 'n' && Math.abs(v.im) < 1e-12 ? v.re : NaN
  } catch { return NaN }
}

export function calcCtx(extra?: Partial<Ctx>): Ctx {
  return makeCtx(getSettings(), { funcs: userFuncs(), ...extra })
}

// évalue une chaîne en nombre réel (champs de paramètres)
export function evalNumber(src: string): number {
  const n = cachedParse(src.trim(), parseOpts)
  if (!n) throw new MathErr('syntax')
  const v = evaluate(n, { ...calcCtx(), strictReal: false })
  if (v.k !== 'n' || Math.abs(v.im) > 1e-12) throw new MathErr('math')
  return v.re
}

export function fmt(x: number, digits?: number): string {
  if (Number.isNaN(x)) return 'indéfini'
  if (!isFinite(x)) return x > 0 ? '∞' : '-∞'
  const s = getSettings()
  const d = digits ?? Math.min(s.digits, 7)
  if (x === 0) return '0'
  const a = Math.abs(x)
  if (a >= 1e-4 && a < 10 ** d) {
    const r = Number(x.toPrecision(d))
    return String(r).replace('e', 'ᴇ')
  }
  return x.toExponential(d - 1).replace(/\.?0+e/, 'e').replace('e+', 'ᴇ').replace('e', 'ᴇ')
}
