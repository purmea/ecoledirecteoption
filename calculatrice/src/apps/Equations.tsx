import { useState } from 'react'
import { useKeys, useOS } from '../os/os'
import { resolve } from '../os/keys'
import { Row, EditLine, Button, useKeepVisible } from '../os/ui'
import { applyEdit, edit, insert, type EditState } from '../os/editing'
import { usePersistent, getSettings, fmtOpts } from '../os/store'
import { parse, freeSymbols, type Node } from '../math/parser'
import { evaluate, num, sub, div, mul, MathErr, type Num, type Val, type Ctx, compileReal } from '../math/evaluate'
import { displayNum } from '../math/format'
import { MathView } from '../math/render'
import { approxRat } from '../math/rational'
import { calcCtx, evalNumber, fmt } from './shared'
import { TOOLBOX } from './Calculs'

// ---------- analyse ----------
function lhsMinusRhs(n: Node): Node {
  if (n.t === 'rel') {
    if (n.op !== '=') throw new Error('Seul le signe = est accepté')
    return { t: 'bin', op: '-', a: n.a, b: { t: 'paren', a: n.b } }
  }
  return n
}
function hasVar(n: Node, vs: Set<string>): boolean {
  for (const s of freeSymbols(n)) if (vs.has(s)) return true
  return false
}
// degré total d'un polynôme en les variables vs, -1 si ce n'est pas un polynôme
function polyDeg(n: Node, vs: Set<string>, ctx: Ctx): number {
  if (!hasVar(n, vs)) return 0
  switch (n.t) {
    case 'sym': return vs.has(n.name) ? 1 : 0
    case 'neg': case 'paren': return polyDeg(n.a, vs, ctx)
    case 'bin': {
      const a = polyDeg(n.a, vs, ctx), b = polyDeg(n.b, vs, ctx)
      if (a < 0 || b < 0) return -1
      if (n.op === '+' || n.op === '-') return Math.max(a, b)
      if (n.op === '*') return a + b
      if (n.op === '/') return b === 0 ? a : -1
      if (n.op === '^') {
        if (b !== 0) return -1
        try {
          const e = evaluate(n.b, ctx)
          if (e.k === 'n' && e.im === 0 && Number.isInteger(e.re) && e.re >= 0 && e.re <= 12) return a * e.re
        } catch { /* */ }
        return -1
      }
      return -1
    }
  }
  return -1
}

type Sol = { label: string; node: Node | null; approx: Node; equal: boolean; re?: number; im?: number }
interface Result { title: string; sols: Sol[]; extra: Sol[]; note?: string; numeric?: boolean }

const P = (s: string) => parse(s)
function show(label: string, v: Num, _ctx?: Ctx): Sol {
  const d = displayNum(v, fmtOpts(getSettings()))
  return { label, node: d.exact, approx: d.approx, equal: d.equal, re: v.re, im: v.im }
}
const byValue = (a: Sol, b: Sol) => (a.re ?? 0) - (b.re ?? 0) || (a.im ?? 0) - (b.im ?? 0)

function evalAt(node: Node, ctx: Ctx, local: Record<string, Val>): Num {
  const v = evaluate(node, { ...ctx, local: { ...(ctx.local ?? {}), ...local }, strictReal: false })
  if (v.k !== 'n') throw new MathErr('math')
  return v
}
function exactInt(k: number): Num { return { k: 'n', re: k, im: 0, ex: 2, q: { n: BigInt(k), d: 1n } } }
const isZero = (v: Num) => Math.abs(v.re) < 1e-13 && Math.abs(v.im) < 1e-13
const isRat = (v: Num) => v.ex === 2 && !v.qi

// partie sans facteur carré : n = k² m
function squareFree(n: bigint): [bigint, bigint] {
  let k = 1n, m = n
  for (let p = 2n; p * p <= m && p < 100000n; p++) while (m % (p * p) === 0n) { m /= p * p; k *= p }
  return [k, m]
}
const gcd = (a: bigint, b: bigint): bigint => { a = a < 0n ? -a : a; b = b < 0n ? -b : b; while (b) [a, b] = [b, a % b]; return a }

// racines exactes d'un trinôme à coefficients rationnels -> chaînes
function quadExact(a: Num, b: Num, c: Num, ctx: Ctx, real: boolean): { delta: Num; roots: (string | null)[]; none?: boolean } {
  const L = { a, b, c }
  const delta = evalAt(P('b^2-4a c'), ctx, L)
  if (isZero(delta)) return { delta, roots: ['-b/(2a)'].map((s) => s) }
  if (real && delta.re < 0) return { delta, roots: [], none: true }
  if (!(isRat(a) && isRat(b) && isRat(c) && isRat(delta))) return { delta, roots: [null, null] }
  // Δ = (n/d) -> √Δ = √(n d)/d = k√m / d
  const dq = delta.q!
  const neg = dq.n < 0n
  const [k, m] = squareFree((neg ? -dq.n : dq.n) * dq.d)
  // racines = (-b ± k√m/d) / (2a). On met tout sur le dénominateur commun.
  // -b/(2a) = p, k/(d·2a) = q
  const two_a = { n: 2n * a.q!.n, d: a.q!.d }
  const p = { n: -b.q!.n * two_a.d, d: b.q!.d * two_a.n }
  const q = { n: k * two_a.d, d: dq.d * two_a.n }
  const norm = (r: { n: bigint; d: bigint }) => { if (r.d < 0n) { r.n = -r.n; r.d = -r.d } const g = gcd(r.n, r.d) || 1n; return { n: r.n / g, d: r.d / g } }
  const pn = norm(p), qn = norm(q)
  const D = (pn.d * qn.d) / gcd(pn.d, qn.d)
  const Pn = pn.n * (D / pn.d), Qn = qn.n * (D / qn.d)
  const unit = neg ? (m === 1n ? 'i' : `√(${m})i`) : (m === 1n ? '' : `√(${m})`)
  if (!neg && m === 1n) return { delta, roots: [null, null] }
  const qa = Qn < 0n ? -Qn : Qn
  const qs = qa === 1n ? unit : `${qa}${unit}`
  const mk = (sgn: '-' | '+') => {
    const body = Pn === 0n ? (sgn === '-' ? `-${qs}` : qs) : `${Pn}${sgn}${qs}`
    return D === 1n ? body : `(${body})/${D}`
  }
  return { delta, roots: [mk(Qn < 0n ? '+' : '-'), mk(Qn < 0n ? '-' : '+')] }
}

function polyCoeffs(f: Node, v: string, deg: number, ctx: Ctx): Num[] {
  const y = Array.from({ length: deg + 1 }, (_, k) => evalAt(f, ctx, { [v]: exactInt(k) }))
  // p, q, r, s = f(0), f(1), f(2), f(3)
  const L: Record<string, Val> = { p: y[0], q: y[1], r: y[2] ?? exactInt(0), s: y[3] ?? exactInt(0) }
  const E = (s: string, extra: Record<string, Val> = {}) => evalAt(P(s), ctx, { ...L, ...extra })
  if (deg === 1) return [E('q-p'), E('p')]
  if (deg === 2) { const a = E('(r-2q+p)/2'); return [a, E('q-p-a', { a }), E('p')] }
  const a = E('(s-3r+3q-p)/6')
  const b = E('(r-2q+p-6a)/2', { a })
  const c = E('q-p-a-b', { a, b })
  return [a, b, c, E('p')]
}

// racines complexes d'un polynôme (Durand–Kerner)
function polyRoots(c: number[]): { re: number; im: number }[] {
  const n = c.length - 1
  const a = c.map((x) => x / c[0])
  let z = Array.from({ length: n }, (_, k) => ({ re: Math.cos(2 * Math.PI * k / n + 0.4) * 1.3, im: Math.sin(2 * Math.PI * k / n + 0.4) * 1.3 }))
  const mulc = (x: { re: number; im: number }, y: { re: number; im: number }) => ({ re: x.re * y.re - x.im * y.im, im: x.re * y.im + x.im * y.re })
  for (let it = 0; it < 500; it++) {
    let delta = 0
    z = z.map((zi, i) => {
      // polynôme évalué en zi (Horner)
      let pv = { re: 1, im: 0 }
      for (let k = 1; k <= n; k++) { pv = mulc(pv, zi); pv.re += a[k] }
      let q = { re: 1, im: 0 }
      z.forEach((zj, j) => { if (j !== i) q = mulc(q, { re: zi.re - zj.re, im: zi.im - zj.im }) })
      const den = q.re * q.re + q.im * q.im || 1e-300
      const w = { re: (pv.re * q.re + pv.im * q.im) / den, im: (pv.im * q.re - pv.re * q.im) / den }
      delta = Math.max(delta, Math.hypot(w.re, w.im))
      return { re: zi.re - w.re, im: zi.im - w.im }
    })
    if (delta < 1e-15) break
  }
  // polissage Newton
  return z.map((r) => {
    let x = r
    for (let it = 0; it < 6; it++) {
      let pv = { re: 1, im: 0 }, dv = { re: 0, im: 0 }
      for (let k = 1; k <= n; k++) { dv = { re: dv.re * x.re - dv.im * x.im + pv.re, im: dv.re * x.im + dv.im * x.re + pv.im }; pv = mulc(pv, x); pv.re += a[k] }
      const den = dv.re * dv.re + dv.im * dv.im
      if (!den) break
      x = { re: x.re - (pv.re * dv.re + pv.im * dv.im) / den, im: x.im - (pv.im * dv.re - pv.re * dv.im) / den }
    }
    if (Math.abs(x.im) < 1e-10 * Math.max(1, Math.abs(x.re))) x = { re: x.re, im: 0 }
    return x
  })
}

function solveNumeric(f: (x: number) => number, a: number, b: number): number[] {
  const N = 2000, h = (b - a) / N
  const out: number[] = []
  const push = (r: number) => { if (Math.abs(r) < 1e-12) r = 0; if (!out.some((o) => Math.abs(o - r) < h / 4)) out.push(r) }
  let x0 = a, y0 = f(a)
  for (let i = 1; i <= N; i++) {
    const x1 = a + i * h, y1 = f(x1)
    if (isFinite(y0) && isFinite(y1)) {
      if (y0 === 0) push(x0)
      else if (Math.sign(y0) !== Math.sign(y1)) {
        let lo = x0, hi = x1, flo = y0
        for (let k = 0; k < 100; k++) { const m = (lo + hi) / 2, fm = f(m); if (Math.sign(fm) === Math.sign(flo)) { lo = m; flo = fm } else hi = m }
        const r = (lo + hi) / 2
        if (Math.abs(f(r)) < 1e-6 * (1 + Math.abs(y0) + Math.abs(y1))) push(r)
      } else if (i < N) {
        // racine double : minimum de |f| touchant 0
        const y2 = f(x1 + h)
        if (Math.abs(y1) < Math.abs(y0) && Math.abs(y1) <= Math.abs(y2)) {
          let lo = x0, hi = x1 + h
          const g = (x: number) => Math.abs(f(x)), gr = (Math.sqrt(5) - 1) / 2
          for (let k = 0; k < 100; k++) { const c = hi - gr * (hi - lo), d = lo + gr * (hi - lo); if (g(c) < g(d)) hi = d; else lo = c }
          const r = (lo + hi) / 2
          if (g(r) < 1e-9 * (1 + Math.abs(y0))) push(r)
        }
      }
    }
    x0 = x1; y0 = y1
    if (out.length >= 10) break
  }
  return out.sort((p, q) => p - q)
}

export function solve(eqs: string[], ctx: Ctx, range: { a: number; b: number }): Result {
  const nodes = eqs.map((e) => lhsMinusRhs(parse(e)))
  const vs = new Set<string>()
  nodes.forEach((n) => freeSymbols(n, vs))
  for (const name of Object.keys(ctx.funcs ?? {})) vs.delete(name)
  const unknowns = [...vs].sort()
  if (!unknowns.length) throw new Error("Aucune inconnue dans l'équation")
  if (unknowns.length > 6) throw new Error("Trop d'inconnues (6 au maximum)")
  const real = ctx.cplx === 'real'
  const local: Record<string, Val> = {}
  const c0: Ctx = { ...ctx, local }

  if (nodes.length === 1 && unknowns.length === 1) {
    const v = unknowns[0], f = nodes[0]
    const deg = polyDeg(f, vs, c0)
    if (deg === 0) throw new Error("L'équation ne dépend pas de " + v)
    if (deg >= 1 && deg <= 3) {
      const co = polyCoeffs(f, v, deg, c0)
      if (isZero(co[0])) {
        // degré réel inférieur (ex. x²−x² + x)
        if (co.every(isZero)) return { title: 'Résultat', sols: [], extra: [], note: 'Tous les nombres sont solutions' }
      } else {
        if (deg === 1) {
          const x = div(sub(exactInt(0), co[1]), co[0]) as Num
          return { title: 'Solution', sols: [show(v, x, ctx)], extra: [] }
        }
        if (deg === 2) {
          const q = quadExact(co[0], co[1], co[2], c0, real)
          const extra = [show('Δ', q.delta, ctx)]
          if (q.none) return { title: 'Solutions', sols: [], extra, note: 'Aucune solution réelle (Δ < 0)' }
          const sols: Sol[] = []
          const L = { a: co[0], b: co[1], c: co[2], D: q.delta }
          if (q.roots.length === 1) sols.push(show(v + '₀', evalAt(P(q.roots[0]!), c0, L), ctx))
          else {
            const formulas = ['(-b-√(D))/(2a)', '(-b+√(D))/(2a)']
            q.roots.forEach((r, i) => {
              const val = evalAt(P(formulas[i]), c0, L)
              const s = show(v + (i ? '₂' : '₁'), val, ctx)
              if (r) { const node = P(r); s.node = node; s.equal = false }
              sols.push(s)
            })
            sols.sort(byValue)
            sols.forEach((s, i) => { s.label = v + (i ? '₂' : '₁') })
          }
          return { title: 'Solutions', sols, extra }
        }
        // degré 3
        const disc = evalAt(P('18a b c d-4b^3d+b^2c^2-4a c^3-27a^2d^2'), c0, { a: co[0], b: co[1], c: co[2], d: co[3] })
        const extra = [show('Δ', disc, ctx)]
        const roots = polyRoots(co.map((x) => x.re))
        const sols: Sol[] = []
        // racine rationnelle -> factorisation exacte
        if (co.every(isRat)) {
          for (const r of roots) {
            if (r.im !== 0) continue
            const ar = approxRat(r.re, 10000, 1e-9)
            if (!ar) continue
            const [pn, pd] = ar
            const rv: Num = { k: 'n', re: pn / pd, im: 0, ex: 2, q: { n: BigInt(pn), d: BigInt(pd) } }
            const fr = evalAt(f, c0, { [v]: rv })
            if (fr.ex === 2 && isZero(fr)) {
              // division synthétique : a x² + (b + a r) x + (c + r(b + a r))
              const a2 = co[0]
              const b2 = evalAt(P('b+a r'), c0, { a: co[0], b: co[1], r: rv })
              const c2 = evalAt(P('c+r B'), c0, { c: co[2], r: rv, B: b2 })
              sols.push(show(v, rv, ctx))
              const q = quadExact(a2, b2, c2, c0, real)
              const L = { a: a2, b: b2, c: c2, D: q.delta }
              if (!q.none) {
                if (q.roots.length === 1) sols.push(show(v, evalAt(P(q.roots[0]!), c0, L), ctx))
                else ['(-b-√(D))/(2a)', '(-b+√(D))/(2a)'].forEach((fm, i) => {
                  const s = show(v, evalAt(P(fm), c0, L), ctx)
                  const r2 = q.roots[i]
                  if (r2) { s.node = P(r2); s.equal = false }
                  sols.push(s)
                })
              }
              break
            }
          }
        }
        if (!sols.length) for (const r of roots) { if (real && r.im !== 0) continue; sols.push(show(v, num(r.re, r.im), ctx)) }
        // dédoublonne et trie
        const uniq: Sol[] = []
        const key = (s: Sol) => s.label + JSON.stringify(s.approx)
        for (const s of sols) if (!uniq.some((u) => key(u) === key(s))) uniq.push(s)
        uniq.sort(byValue)
        uniq.forEach((s, i) => { s.label = v + (uniq.length > 1 ? '₁₂₃'[i] : '₀') })
        return { title: 'Solutions', sols: uniq, extra, note: uniq.length ? undefined : 'Aucune solution réelle' }
      }
    }
    // résolution approchée
    const fx = compileReal(f, v, c0)
    const roots = solveNumeric(fx, range.a, range.b)
    return {
      title: `Solutions approchées sur [${fmt(range.a)} ; ${fmt(range.b)}]`,
      sols: roots.map((r, i) => show(roots.length > 1 ? v + subscript(i + 1) : v, num(r), { ...ctx })).map((s) => ({ ...s, node: null })),
      extra: [], numeric: true,
      note: roots.length ? undefined : 'Aucune solution trouvée dans cet intervalle',
    }
  }

  // ---------- systèmes linéaires ----------
  if (nodes.length !== unknowns.length) throw new Error(`${unknowns.length} inconnue${unknowns.length > 1 ? 's' : ''} pour ${nodes.length} équation${nodes.length > 1 ? 's' : ''}`)
  for (const n of nodes) { const d = polyDeg(n, vs, c0); if (d < 0 || d > 1) throw new Error('Système non linéaire : non pris en charge') }
  const zero = Object.fromEntries(unknowns.map((u) => [u, exactInt(0)]))
  const m = unknowns.length
  const A: Num[][] = nodes.map((n) => {
    const g0 = evalAt(n, c0, zero)
    const row = unknowns.map((u) => sub(evalAt(n, c0, { ...zero, [u]: exactInt(1) }), g0) as Num)
    row.push(sub(exactInt(0), g0) as Num)
    return row
  })
  // Gauss-Jordan exact
  let rank = 0
  const piv: number[] = []
  for (let c = 0; c < m && rank < m; c++) {
    let p = -1
    for (let r = rank; r < m; r++) if (!isZero(A[r][c])) { p = r; break }
    if (p < 0) continue
    ;[A[rank], A[p]] = [A[p], A[rank]]
    const pv = A[rank][c]
    A[rank] = A[rank].map((x) => div(x, pv) as Num)
    for (let r = 0; r < m; r++) if (r !== rank && !isZero(A[r][c])) {
      const f = A[r][c]
      A[r] = A[r].map((x, j) => sub(x, mul(f, A[rank][j])) as Num)
    }
    piv.push(c); rank++
  }
  if (rank < m) {
    for (let r = rank; r < m; r++) if (!isZero(A[r][m])) return { title: 'Résultat', sols: [], extra: [], note: 'Le système n\'admet aucune solution' }
    return { title: 'Résultat', sols: [], extra: [], note: 'Le système admet une infinité de solutions' }
  }
  return { title: 'Solution', sols: unknowns.map((u, i) => show(u, A[i][m], ctx)), extra: [] }
}
const subscript = (n: number) => String(n).split('').map((c) => '₀₁₂₃₄₅₆₇₈₉'[+c]).join('')

const TEMPLATES = [
  { label: 'Équation du 1er degré', hint: '2x+3=0', eqs: ['2x+3=0'] },
  { label: 'Équation du 2nd degré', hint: 'x²−x−1=0', eqs: ['x^2-x-1=0'] },
  { label: 'Équation du 3e degré', hint: 'x³−6x²…', eqs: ['x^3-6x^2+11x-6=0'] },
  { label: 'Système 2×2', eqs: ['x+y=10', 'x-y=2'] },
  { label: 'Système 3×3', eqs: ['x+y+z=6', '2x-y+z=3', 'x+2y-z=2'] },
  { label: 'Équation quelconque', hint: 'cos(x)=x', eqs: ['cos(x)=x'] },
]

export default function Equations() {
  const os = useOS()
  const [eqs, setEqs] = usePersistent<string[]>('eq:list', [])
  const [range, setRange] = usePersistent('eq:range', { a: -10, b: 10 })
  const [sel, setSel] = useState(0)
  const [editing, setEditing] = useState<null | { idx: number; st: EditState }>(null)
  const [res, setRes] = useState<Result | null>(null)
  const [rsel, setRsel] = useState(0)
  const ref = useKeepVisible(res ? rsel : sel)
  const n = eqs.length

  function run(list = eqs, rg = range) {
    try {
      const r = solve(list, calcCtx(), rg)
      setRes(r); setRsel(0)
    } catch (e) {
      const m = (e as Error)?.message
      os.toast(e instanceof TypeError || e instanceof RangeError || !m ? 'Erreur mathématique' : m)
    }
  }
  function changeRange() {
    os.prompt('Borne inférieure', fmt(range.a), (a) => {
      try {
        const av = evalNumber(a)
        os.prompt('Borne supérieure', fmt(range.b), (b) => {
          try { const bv = evalNumber(b); if (bv <= av) throw 0; const rg = { a: av, b: bv }; setRange(rg); run(eqs, rg) } catch { os.toast('Intervalle incorrect') }
        })
      } catch { os.toast('Valeur incorrecte') }
    })
  }

  useKeys((ev) => {
    if (editing) {
      const r = resolve(ev, 'math')
      if (r.action === 'exe' || r.action === 'ok') {
        const t = editing.st.text.trim()
        if (!t) { setEqs(eqs.filter((_, j) => j !== editing.idx)); setEditing(null); return true }
        try { parse(t) } catch { os.toast('Erreur de syntaxe'); return true }
        setEqs(eqs.map((e, j) => (j === editing.idx ? t : e)))
        setEditing(null); setSel(Math.min(editing.idx + 1, eqs.length)); return true
      }
      if (r.action === 'back') { if (!eqs[editing.idx]) setEqs(eqs.filter((_, j) => j !== editing.idx)); setEditing(null); return true }
      if (r.action === 'xnt') { setEditing({ ...editing, st: insert(editing.st, 'x') }); return true }
      if (r.action === 'toolbox') { os.openMenu({ title: 'Outils', items: TOOLBOX, onInsert: (t) => setEditing((e) => e && { ...e, st: insert(e.st, t) }) }); return true }
      const st = applyEdit(editing.st, r)
      if (st) setEditing({ ...editing, st })
      return true
    }
    const r = resolve(ev, 'nav')
    if (res) {
      const rows = res.sols.length + res.extra.length + (res.numeric ? 1 : 0)
      if (r.action === 'back' || r.action === 'left') { setRes(null); return true }
      if (r.action === 'up') setRsel(Math.max(0, rsel - 1))
      else if (r.action === 'down') setRsel(Math.min(Math.max(0, rows - 1), rsel + 1))
      else if ((r.action === 'ok' || r.action === 'exe') && res.numeric && rsel === rows - 1) changeRange()
      return true
    }
    const last = n + 1 // bouton résoudre
    if (r.action === 'up') { setSel(Math.max(0, sel - 1)); return true }
    if (r.action === 'down') { setSel(Math.min(n === 0 ? n : last, sel + 1)); return true }
    if (sel === last) {
      if (r.action === 'ok' || r.action === 'exe') run()
      else if (r.action === 'back') return false
      return true
    }
    if (sel === n) {
      if (r.action === 'ok' || r.action === 'exe') {
        if (n >= 6) { os.toast('6 équations au maximum'); return true }
        setEqs([...eqs, '']); setEditing({ idx: n, st: edit() }); return true
      }
      if (r.action === 'toolbox') {
        os.openMenu({ title: 'Modèles', items: TEMPLATES.map((t) => ({ label: t.label, hint: t.hint, run: () => { setEqs(t.eqs); setSel(t.eqs.length + 1) } })) })
        return true
      }
      if (r.action === 'text' && r.text) { setEqs([...eqs, '']); setEditing({ idx: n, st: insert(edit(), r.text) }); return true }
      if (r.action === 'xnt') { setEqs([...eqs, '']); setEditing({ idx: n, st: insert(edit(), 'x') }); return true }
      return r.action !== 'back'
    }
    // ligne d'équation
    if (r.action === 'ok' || r.action === 'exe') { setEditing({ idx: sel, st: edit(eqs[sel]) }); return true }
    if (r.action === 'backspace' || r.action === 'clear') { setEqs(eqs.filter((_, j) => j !== sel)); setSel(Math.max(0, Math.min(sel, n - 2))); return true }
    if (r.action === 'toolbox') {
      os.openMenu({ title: 'Équation', items: [
        { label: 'Modifier', run: () => setEditing({ idx: sel, st: edit(eqs[sel]) }) },
        { label: 'Supprimer', run: () => { setEqs(eqs.filter((_, j) => j !== sel)); setSel(Math.max(0, sel - 1)) } },
        { label: 'Tout effacer', run: () => { setEqs([]); setSel(0) } },
      ] })
      return true
    }
    if (r.action === 'text' && r.text) { setEditing({ idx: sel, st: insert(edit(), r.text) }); return true }
    return r.action !== 'back'
  })

  if (res) {
    const rows = [...res.sols, ...res.extra]
    return (
      <div className="scroll" ref={ref}>
        <div className="section-title">{res.title}</div>
        {res.note && <div className="note" style={{ fontSize: 12, color: 'var(--ink)', padding: '8px 10px' }}>{res.note}</div>}
        <div className="list" style={{ paddingTop: 0 }}>
          {rows.map((x, i) => (
            <div key={i} className={'row eqsol' + (i === rsel ? ' sel' : '') + (i === 0 ? ' first' : '') + (i === rows.length - 1 && !res.numeric ? ' last' : '')}>
              <span className="m eq-lab">{x.label} =</span>
              <span className="eq-val">
                {x.node && <><MathView node={x.node} /><span className="eqs">{x.equal ? '=' : '≈'}</span></>}
                <MathView node={x.approx} className={x.node ? 'approx' : ''} />
              </span>
            </div>
          ))}
          {res.numeric && <Row selected={rsel === rows.length} className={rows.length ? 'last' : 'first last'} chevron>Modifier l'intervalle de recherche</Row>}
        </div>
      </div>
    )
  }

  return (
    <div className="scroll" ref={ref}>
      <div className="list">
        {eqs.map((e, i) => (
          <div key={i} className={'row eqrow' + (i === sel ? ' sel' : '') + (i === 0 ? ' first' : '')}>
            <span className="eq-num">E{i + 1}</span>
            {editing?.idx === i ? <EditLine state={editing.st} className="field eq-edit" /> : (() => {
              try { return <MathView node={parse(e)} /> } catch { return <span className="m">{e}</span> }
            })()}
          </div>
        ))}
        <Row selected={sel === n} className={'add' + (n === 0 ? ' first' : '') + ' last'}>+ Ajouter une équation</Row>
      </div>
      {n === 0 && <div className="note" style={{ textAlign: 'center' }}>Touche <b>outils</b> sur « Ajouter » : modèles d'équations.<br />Le signe = s'obtient avec ⇧ puis π.</div>}
      {n > 0 && <div style={{ padding: '2px 6px 8px' }}><Button selected={sel === n + 1} wide>{n > 1 ? 'Résoudre le système' : "Résoudre l'équation"}</Button></div>}
    </div>
  )
}
