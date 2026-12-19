import { useState, type ReactNode } from 'react'
import { useKeys, useOS } from '../os/os'
import { resolve } from '../os/keys'
import { Row, Button, useKeepVisible } from '../os/ui'
import { usePersistent } from '../os/store'
import { PlotCanvas, drawAxes, mapper, type Win } from '../os/plot'
import * as S from '../math/special'
import { evalNumber, fmt } from './shared'

interface Param { key: string; label: string; def: number; ok: (v: number, p: Record<string, number>) => boolean; hint: string }
export interface Dist {
  id: string; name: string; discrete: boolean; params: Param[]
  pdf: (x: number, p: Record<string, number>) => number
  cdf: (x: number, p: Record<string, number>) => number
  range: (p: Record<string, number>) => [number, number]
  thumb: ReactNode
}
const isInt = (v: number) => Number.isInteger(v)
const pos = (v: number) => v > 0
const prob = (v: number) => v >= 0 && v <= 1

const th = (d: string, fill = true) => (
  <svg viewBox="0 0 28 16" className="dthumb"><path d="M1 15.5 H27" stroke="#b6c0cb" strokeWidth="1" /><path d={d} fill={fill ? '#0d7c7244' : 'none'} stroke="#0d7c72" strokeWidth="1.5" strokeLinejoin="round" /></svg>
)
const bars = (hs: number[]) => (
  <svg viewBox="0 0 28 16" className="dthumb">{hs.map((h, i) => <rect key={i} x={2 + i * 3.4} y={15.5 - h} width="2.4" height={h} fill="#e8604c" rx=".5" />)}</svg>
)

export const DISTS: Dist[] = [
  { id: 'binom', name: 'Binomiale', discrete: true, thumb: bars([1, 4, 9, 13, 9, 4, 1]),
    params: [{ key: 'n', label: 'n', def: 20, ok: (v) => isInt(v) && v >= 0 && v <= 1e7, hint: 'Nombre de répétitions' }, { key: 'p', label: 'p', def: 0.5, ok: prob, hint: 'Probabilité de succès' }],
    pdf: (x, p) => S.binomPdf(x, p.n, p.p), cdf: (x, p) => S.binomCdf(x, p.n, p.p),
    range: (p) => { const m = p.n * p.p, s = Math.sqrt(p.n * p.p * (1 - p.p)); return [Math.max(0, Math.floor(m - 4.5 * s - 1)), Math.min(p.n, Math.ceil(m + 4.5 * s + 1))] } },
  { id: 'unif', name: 'Uniforme', discrete: false, thumb: th('M4 15.5 V6 H24 V15.5'),
    params: [{ key: 'a', label: 'a', def: -1, ok: () => true, hint: 'Borne inférieure' }, { key: 'b', label: 'b', def: 1, ok: (v, p) => v > p.a, hint: 'Borne supérieure (b > a)' }],
    pdf: (x, p) => (x >= p.a && x <= p.b ? 1 / (p.b - p.a) : 0), cdf: (x, p) => (x <= p.a ? 0 : x >= p.b ? 1 : (x - p.a) / (p.b - p.a)),
    range: (p) => { const w = p.b - p.a; return [p.a - w * 0.3, p.b + w * 0.3] } },
  { id: 'exp', name: 'Exponentielle', discrete: false, thumb: th('M2 15.5 V2 C 6 9, 12 13, 27 15'),
    params: [{ key: 'l', label: 'λ', def: 1, ok: pos, hint: 'Paramètre λ > 0' }],
    pdf: (x, p) => (x < 0 ? 0 : p.l * Math.exp(-p.l * x)), cdf: (x, p) => (x < 0 ? 0 : 1 - Math.exp(-p.l * x)),
    range: (p) => [-0.4 / p.l, 5 / p.l] },
  { id: 'norm', name: 'Normale', discrete: false, thumb: th('M1 15 C 8 15, 10 2, 14 2 S 20 15, 27 15'),
    params: [{ key: 'm', label: 'μ', def: 0, ok: () => true, hint: 'Espérance' }, { key: 's', label: 'σ', def: 1, ok: pos, hint: 'Écart type σ > 0' }],
    pdf: (x, p) => S.normPdf(x, p.m, p.s), cdf: (x, p) => S.normCdf(x, p.m, p.s), range: (p) => [p.m - 4 * p.s, p.m + 4 * p.s] },
  { id: 'chi2', name: 'Khi-deux', discrete: false, thumb: th('M1 15.5 C 4 2, 7 3, 12 10 S 22 15, 27 15'),
    params: [{ key: 'k', label: 'k', def: 3, ok: (v) => isInt(v) && v >= 1 && v <= 10000, hint: 'Degrés de liberté' }],
    pdf: (x, p) => S.chi2Pdf(x, p.k), cdf: (x, p) => S.chi2Cdf(x, p.k), range: (p) => [-0.5, Math.max(8, p.k + 5 * Math.sqrt(2 * p.k))] },
  { id: 'student', name: 'Student', discrete: false, thumb: th('M1 13 C 8 13, 10 3, 14 3 S 20 13, 27 13'),
    params: [{ key: 'k', label: 'k', def: 5, ok: (v) => v > 0, hint: 'Degrés de liberté' }],
    pdf: (x, p) => S.studentPdf(x, p.k), cdf: (x, p) => S.studentCdf(x, p.k), range: (p) => [-5 - 5 / p.k, 5 + 5 / p.k] },
  { id: 'geom', name: 'Géométrique', discrete: true, thumb: bars([13, 9, 6, 4, 3, 2, 1]),
    params: [{ key: 'p', label: 'p', def: 0.3, ok: (v) => v > 0 && v <= 1, hint: 'Probabilité de succès' }],
    pdf: (x, p) => S.geomPdf(x, p.p), cdf: (x, p) => S.geomCdf(x, p.p), range: (p) => [0, Math.max(5, Math.ceil(Math.log(0.002) / Math.log(1 - Math.min(0.999, p.p))))] },
  { id: 'hyper', name: 'Hypergéométrique', discrete: true, thumb: bars([2, 6, 11, 12, 7, 3, 1]),
    params: [{ key: 'N', label: 'N', def: 50, ok: (v) => isInt(v) && v >= 1, hint: 'Taille de la population' }, { key: 'K', label: 'K', def: 20, ok: (v, p) => isInt(v) && v >= 0 && v <= p.N, hint: 'Nombre de succès' }, { key: 'n', label: 'n', def: 10, ok: (v, p) => isInt(v) && v >= 0 && v <= p.N, hint: 'Taille du tirage' }],
    pdf: (x, p) => S.hyperPdf(x, p.N, p.K, p.n), cdf: (x, p) => S.hyperCdf(x, p.N, p.K, p.n), range: (p) => [Math.max(0, p.n - (p.N - p.K)), Math.min(p.n, p.K)] },
  { id: 'poisson', name: 'Poisson', discrete: true, thumb: bars([5, 12, 13, 9, 5, 2, 1]),
    params: [{ key: 'l', label: 'λ', def: 4, ok: pos, hint: 'Paramètre λ > 0' }],
    pdf: (x, p) => S.poissonPdf(x, p.l), cdf: (x, p) => S.poissonCdf(x, p.l), range: (p) => [0, Math.ceil(p.l + 5 * Math.sqrt(p.l) + 3)] },
  { id: 'fisher', name: 'Fisher', discrete: false, thumb: th('M1 15.5 C 3 3, 6 3, 10 9 S 20 15, 27 15'),
    params: [{ key: 'd1', label: 'd₁', def: 5, ok: pos, hint: 'Degrés de liberté du numérateur' }, { key: 'd2', label: 'd₂', def: 10, ok: pos, hint: 'Degrés de liberté du dénominateur' }],
    pdf: (x, p) => S.fisherPdf(x, p.d1, p.d2), cdf: (x, p) => S.fisherCdf(x, p.d1, p.d2), range: () => [-0.2, 5] },
]

type CalcType = 'le' | 'range' | 'ge' | 'eq'
const CALC_LABEL: Record<CalcType, string> = { le: 'P(X ≤ a)', range: 'P(a ≤ X ≤ b)', ge: 'P(X ≥ a)', eq: 'P(X = a)' }

export function prob_(d: Dist, P: Record<string, number>, t: CalcType, a: number, b: number): number {
  if (d.discrete) {
    if (t === 'le') return d.cdf(Math.floor(a + 1e-9), P)
    if (t === 'ge') return 1 - d.cdf(Math.ceil(a - 1e-9) - 1, P)
    if (t === 'eq') return Number.isInteger(a) ? d.pdf(a, P) : 0
    return b < a ? 0 : d.cdf(Math.floor(b + 1e-9), P) - d.cdf(Math.ceil(a - 1e-9) - 1, P)
  }
  if (t === 'le') return d.cdf(a, P)
  if (t === 'ge') return 1 - d.cdf(a, P)
  if (t === 'eq') return 0
  return b < a ? 0 : d.cdf(b, P) - d.cdf(a, P)
}

export default function Probabilites() {
  const os = useOS()
  const [st, setSt] = usePersistent('proba:state', { dist: 3, step: 0 as 0 | 1 | 2, params: {} as Record<string, Record<string, number>>, type: 'le' as CalcType, a: 0, b: 1 })
  const [sel, setSel] = useState(0)
  const listRef = useKeepVisible(sel)
  const d = DISTS[st.dist]
  const P: Record<string, number> = {}
  for (const p of d.params) P[p.key] = st.params[d.id]?.[p.key] ?? p.def
  const set = (p: Partial<typeof st>) => setSt({ ...st, ...p })
  const types: CalcType[] = d.discrete ? ['le', 'range', 'ge', 'eq'] : ['le', 'range', 'ge']
  const result = prob_(d, P, st.type, st.a, st.b)
  const fields = st.type === 'range' ? ['type', 'a', 'b', 'p'] : ['type', 'a', 'p']

  function editParam(i: number) {
    const p = d.params[i]
    os.prompt(`${p.label} — ${p.hint}`, String(P[p.key]), (v) => {
      try {
        const x = evalNumber(v)
        if (!p.ok(x, P)) throw 0
        set({ params: { ...st.params, [d.id]: { ...P, [p.key]: x } } })
      } catch { os.toast('Valeur non autorisée') }
    })
  }
  function editField(f: string) {
    if (f === 'type') {
      os.openMenu({ title: 'Calcul', items: types.map((t) => ({ label: CALC_LABEL[t], run: () => set({ type: t }) })) })
      return
    }
    if (f === 'a' || f === 'b') {
      os.prompt(f + ' =', String(f === 'a' ? st.a : st.b), (v) => { try { const x = evalNumber(v); set(f === 'a' ? { a: x } : { b: x }) } catch { os.toast('Valeur incorrecte') } })
      return
    }
    // saisie d'une probabilité -> recherche de a
    os.prompt('Probabilité p =', fmt(result), (v) => {
      try {
        const p = evalNumber(v)
        if (p < 0 || p > 1 || st.type === 'eq') throw 0
        const [lo, hi] = d.range(P)
        let a: number
        if (st.type === 'range') {
          const target = (x: number) => prob_(d, P, 'range', st.a, x)
          if (p > prob_(d, P, 'ge', st.a, 0) + 1e-12) throw 0
          a = d.discrete ? S.invDiscrete((k) => target(k), p, Math.ceil(st.a), hi * 4 + 10) : S.invert(target, p, st.a, hi)
          set({ b: a }); return
        }
        const cdf = st.type === 'le' ? (x: number) => prob_(d, P, 'le', x, 0) : (x: number) => 1 - prob_(d, P, 'ge', x, 0)
        const target = st.type === 'le' ? p : 1 - p
        a = d.discrete ? S.invDiscrete(cdf, target, lo, hi * 4 + 10) : S.invert(cdf, target, lo, hi)
        set({ a })
      } catch { os.toast('Probabilité incorrecte') }
    })
  }

  useKeys((ev) => {
    const r = resolve(ev, 'nav')
    if (st.step === 0) {
      if (r.action === 'up') setSel(Math.max(0, sel - 1))
      else if (r.action === 'down') setSel(Math.min(DISTS.length - 1, sel + 1))
      else if (r.action === 'ok' || r.action === 'exe' || r.action === 'right') { setSt({ ...st, dist: sel, step: 1, type: DISTS[sel].discrete || st.type !== 'eq' ? st.type : 'le' }); setSel(0) }
      else return false
      return true
    }
    if (st.step === 1) {
      const n = d.params.length
      if (r.action === 'up') setSel(Math.max(0, sel - 1))
      else if (r.action === 'down') setSel(Math.min(n, sel + 1))
      else if (r.action === 'ok' || r.action === 'exe') { if (sel === n) { set({ step: 2 }); setSel(0) } else editParam(sel) }
      else if (r.action === 'back' || r.action === 'left') { set({ step: 0 }); setSel(st.dist) }
      else if (r.action === 'text' && sel < n) editParam(sel)
      return true
    }
    if (r.action === 'left') setSel(Math.max(0, sel - 1))
    else if (r.action === 'right') setSel(Math.min(fields.length - 1, sel + 1))
    else if (r.action === 'ok' || r.action === 'exe') editField(fields[Math.min(sel, fields.length - 1)])
    else if (r.action === 'back' || r.action === 'up') { set({ step: 1 }); setSel(d.params.length) }
    return true
  })

  if (st.step === 0) {
    return (
      <div className="scroll" ref={listRef}>
        <div className="section-title">Choisir une loi de probabilité</div>
        <div className="list">
          {DISTS.map((x, i) => <Row key={x.id} selected={i === sel} chevron>{x.thumb}{x.name}</Row>)}
        </div>
      </div>
    )
  }
  if (st.step === 1) {
    return (
      <div className="scroll">
        <div className="section-title">Loi {d.name.toLowerCase()} — paramètres</div>
        <div className="list">
          {d.params.map((p, i) => (
            <Row key={p.key} selected={i === sel} value={<span style={{ fontFamily: 'var(--mono)', color: '#1b232c', fontSize: 12.5 }}>{fmt(P[p.key])}</span>}>
              <span style={{ fontFamily: 'var(--mono)', fontWeight: 600, width: 16 }}>{p.label}</span>
              <span style={{ color: '#6a7684', fontSize: 11 }}>{p.hint}</span>
            </Row>
          ))}
        </div>
        <div style={{ padding: '8px 6px' }}><Button selected={sel === d.params.length} wide>Suivant</Button></div>
      </div>
    )
  }

  // calcul + graphique
  const [lo, hi] = d.range(P)
  const inRegion = (x: number) => st.type === 'le' ? x <= st.a + 1e-9 : st.type === 'ge' ? x >= st.a - 1e-9 : st.type === 'eq' ? Math.abs(x - st.a) < 1e-9 : x >= st.a - 1e-9 && x <= st.b + 1e-9
  const fsel = Math.min(sel, fields.length - 1)
  const Field = ({ f, children }: { f: string; children: ReactNode }) => (
    <span className={'pfield' + (fields[fsel] === f ? ' sel' : '')}>{children}</span>
  )
  const typeLabel = st.type === 'range' ? <>P(<Field f="a">{fmt(st.a)}</Field> ≤ X ≤ <Field f="b">{fmt(st.b)}</Field>)</> : st.type === 'le' ? <>P(X ≤ <Field f="a">{fmt(st.a)}</Field>)</> : st.type === 'ge' ? <>P(X ≥ <Field f="a">{fmt(st.a)}</Field>)</> : <>P(X = <Field f="a">{fmt(st.a)}</Field>)</>
  return (
    <>
      <PlotCanvas deps={[st, d.id]} draw={(ctx, w, h) => {
        let ymax = 0
        if (d.discrete) for (let k = Math.ceil(lo); k <= hi; k++) ymax = Math.max(ymax, d.pdf(k, P))
        else for (let i = 0; i <= 300; i++) { const y = d.pdf(lo + (hi - lo) * i / 300, P); if (isFinite(y)) ymax = Math.max(ymax, y) }
        ymax = Math.min(ymax, d.id === 'exp' ? P.l : ymax) || 1
        const win: Win = { xmin: lo - (d.discrete ? 1 : 0), xmax: hi + (d.discrete ? 1 : 0), ymin: -ymax * 0.12, ymax: ymax * 1.18 }
        drawAxes(ctx, win, w, h, { xLabelsOnly: true })
        const { X, Y } = mapper(win, w, h)
        if (d.discrete) {
          const n = hi - lo + 1
          const bw = Math.max(1, Math.min(14, (w / (n + 2)) * 0.7))
          for (let k = Math.ceil(lo); k <= hi; k++) {
            const y = d.pdf(k, P)
            ctx.fillStyle = inRegion(k) ? '#e8604c' : '#c4ccd5'
            ctx.fillRect(X(k) - bw / 2, Y(y), bw, Y(0) - Y(y))
          }
        } else {
          ctx.fillStyle = '#e8604c55'
          ctx.beginPath()
          let started = false
          for (let i = 0; i <= w; i++) {
            const x = win.xmin + (win.xmax - win.xmin) * i / w
            if (!inRegion(x)) { if (started) { ctx.lineTo(i, Y(0)); ctx.closePath(); ctx.fill(); ctx.beginPath(); started = false } continue }
            const y = Math.min(d.pdf(x, P), ymax * 1.5)
            if (!started) { ctx.moveTo(i, Y(0)); started = true }
            ctx.lineTo(i, Y(isFinite(y) ? y : 0))
          }
          if (started) { ctx.lineTo(w, Y(0)); ctx.closePath(); ctx.fill() }
          ctx.strokeStyle = '#0d7c72'; ctx.lineWidth = 2; ctx.beginPath()
          for (let i = 0; i <= w; i++) { const x = win.xmin + (win.xmax - win.xmin) * i / w; const y = Math.min(d.pdf(x, P), ymax * 1.5); if (i) ctx.lineTo(i, Y(isFinite(y) ? y : 0)); else ctx.moveTo(i, Y(isFinite(y) ? y : 0)) }
          ctx.stroke()
        }
      }} />
      <div className="pcalc">
        <Field f="type"><span style={{ fontSize: 9 }}>▾</span></Field>
        <span className="pexpr">{typeLabel}</span>
        <span>=</span>
        <Field f="p">{fmt(result, 8)}</Field>
      </div>
    </>
  )
}
