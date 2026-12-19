import { useState } from 'react'
import { useKeys, useOS } from '../os/os'
import { resolve } from '../os/keys'
import { Row, Button, useKeepVisible } from '../os/ui'
import { usePersistent } from '../os/store'
import { evalNumber, fmt } from './shared'

interface Param { key: string; label: string; hint: string; def: number }
type Mode = 'simple' | 'compound'

const SIMPLE: Param[] = [
  { key: 'n', label: 'n', hint: 'Durée en jours', def: 90 },
  { key: 'r', label: 'r%', hint: 'Taux annuel', def: 3 },
  { key: 'P', label: 'P', hint: 'Capital placé', def: 1000 },
  { key: 'I', label: 'I', hint: 'Intérêts', def: 0 },
]
const COMPOUND: Param[] = [
  { key: 'N', label: 'N', hint: 'Nombre de versements', def: 120 },
  { key: 'R', label: 'R%', hint: 'Taux annuel', def: 4 },
  { key: 'PV', label: 'VA', hint: 'Valeur actuelle', def: 10000 },
  { key: 'PMT', label: 'Vers.', hint: 'Montant de chaque versement', def: 0 },
  { key: 'FV', label: 'VF', hint: 'Valeur future', def: 0 },
]
const EXTRA_COMPOUND = [
  { key: 'PY', label: 'V/an', hint: 'Versements par an', def: 12 },
  { key: 'CY', label: 'C/an', hint: 'Capitalisations par an', def: 12 },
]

function simpleSolve(u: string, v: Record<string, number>, base: number): number {
  const t = v.n / base, r = v.r / 100
  switch (u) {
    case 'I': return v.P * r * t
    case 'P': return v.I / (r * t)
    case 'r': return 100 * v.I / (v.P * t)
    case 'n': return base * v.I / (v.P * r)
  }
  return NaN
}

// PV·(1+i)^N + PMT·(1+i·G)·((1+i)^N − 1)/i + FV = 0
function tvm(N: number, R: number, PV: number, PMT: number, FV: number, PY: number, CY: number, begin: boolean) {
  const i = Math.pow(1 + R / 100 / CY, CY / PY) - 1
  const G = begin ? 1 : 0
  if (Math.abs(i) < 1e-14) return PV + PMT * N + FV
  const g = Math.pow(1 + i, N)
  return PV * g + PMT * (1 + i * G) * (g - 1) / i + FV
}
function compoundSolve(u: string, v: Record<string, number>, begin: boolean): number {
  const { N, R, PV, PMT, FV, PY, CY } = v
  const i = Math.pow(1 + R / 100 / CY, CY / PY) - 1
  const G = begin ? 1 : 0
  const zero = Math.abs(i) < 1e-14
  const g = Math.pow(1 + i, N)
  switch (u) {
    case 'PV': return zero ? -(PMT * N + FV) : -(PMT * (1 + i * G) * (g - 1) / i + FV) / g
    case 'FV': return zero ? -(PV + PMT * N) : -(PV * g + PMT * (1 + i * G) * (g - 1) / i)
    case 'PMT': return zero ? -(PV + FV) / N : -(PV * g + FV) * i / ((1 + i * G) * (g - 1))
    case 'N': {
      if (zero) return -(PV + FV) / PMT
      const a = PMT * (1 + i * G) / i
      return Math.log((a - FV) / (PV + a)) / Math.log(1 + i)
    }
    case 'R': {
      // recherche du taux par dichotomie sur [-99 % ; 1000 %]
      const f = (r: number) => tvm(N, r, PV, PMT, FV, PY, CY, begin)
      let lo = -99, hi = 1000
      const flo = f(lo), fhi = f(hi)
      if (!isFinite(flo) || !isFinite(fhi) || Math.sign(flo) === Math.sign(fhi)) {
        // essaie de trouver un changement de signe sur une grille
        let prev = f(-50), found = false
        for (let r = -49; r <= 200; r += 0.5) { const c = f(r); if (isFinite(prev) && isFinite(c) && Math.sign(prev) !== Math.sign(c)) { lo = r - 0.5; hi = r; found = true; break } prev = c }
        if (!found) return NaN
      }
      let slo = Math.sign(f(lo))
      for (let k = 0; k < 200; k++) {
        const m = (lo + hi) / 2, sm = Math.sign(f(m))
        if (sm === 0) return m
        if (sm === slo) { lo = m; slo = sm } else hi = m
      }
      return (lo + hi) / 2
    }
  }
  return NaN
}

export default function Finance() {
  const os = useOS()
  const [st, setSt] = usePersistent('fin:state', {
    mode: 'compound' as Mode, step: 0 as 0 | 1 | 2 | 3, unknown: 'PMT',
    vals: {} as Record<string, number>, base: 360, begin: false,
  })
  const [sel, setSel] = useState(0)
  const ref = useKeepVisible(sel)
  const set = (p: Partial<typeof st>) => setSt({ ...st, ...p })
  const params = st.mode === 'simple' ? SIMPLE : COMPOUND
  const val = (p: { key: string; def: number }) => st.vals[st.mode + p.key] ?? p.def
  const V: Record<string, number> = {}
  for (const p of [...params, ...EXTRA_COMPOUND]) V[p.key] = val(p)

  // champs de l'étape 2 : paramètres connus + options
  type Item = { kind: 'p'; p: Param } | { kind: 'base' } | { kind: 'begin' } | { kind: 'go' }
  const items: Item[] = params.filter((p) => p.key !== st.unknown).map((p) => ({ kind: 'p' as const, p }))
  if (st.mode === 'simple') items.push({ kind: 'base' })
  else { for (const p of EXTRA_COMPOUND) items.push({ kind: 'p', p }); items.push({ kind: 'begin' }) }
  items.push({ kind: 'go' })

  const result = st.step === 3 ? (st.mode === 'simple' ? simpleSolve(st.unknown, V, st.base) : compoundSolve(st.unknown, V, st.begin)) : NaN
  const unknownParam = params.find((p) => p.key === st.unknown)!

  function editItem(it: Item) {
    if (it.kind === 'go') { set({ step: 3 }); setSel(0); return }
    if (it.kind === 'base') { set({ base: st.base === 360 ? 365 : 360 }); return }
    if (it.kind === 'begin') { set({ begin: !st.begin }); return }
    os.prompt(`${it.p.label} — ${it.p.hint}`, fmt(val(it.p), 10), (t) => {
      try { const x = evalNumber(t); set({ vals: { ...st.vals, [st.mode + it.p.key]: x } }) } catch { os.toast('Valeur incorrecte') }
    })
  }

  useKeys((ev) => {
    const r = resolve(ev, 'nav')
    if (st.step === 0) {
      if (r.action === 'up' || r.action === 'down') setSel(r.action === 'up' ? 0 : 1)
      else if (r.action === 'ok' || r.action === 'exe' || r.action === 'right') {
        const mode: Mode = sel === 0 ? 'simple' : 'compound'
        set({ mode, step: 1, unknown: mode === 'simple' ? 'I' : 'PMT' }); setSel(mode === 'simple' ? 3 : 3)
      } else return false
      return true
    }
    if (st.step === 1) {
      if (r.action === 'up') setSel(Math.max(0, sel - 1))
      else if (r.action === 'down') setSel(Math.min(params.length - 1, sel + 1))
      else if (r.action === 'ok' || r.action === 'exe' || r.action === 'right') { set({ unknown: params[sel].key, step: 2 }); setSel(0) }
      else if (r.action === 'back' || r.action === 'left') { set({ step: 0 }); setSel(st.mode === 'simple' ? 0 : 1) }
      return true
    }
    if (st.step === 2) {
      if (r.action === 'up') setSel(Math.max(0, sel - 1))
      else if (r.action === 'down') setSel(Math.min(items.length - 1, sel + 1))
      else if (r.action === 'ok' || r.action === 'exe') editItem(items[Math.min(sel, items.length - 1)])
      else if (r.action === 'text' && items[sel]?.kind === 'p') editItem(items[sel])
      else if (r.action === 'back') { set({ step: 1 }); setSel(params.findIndex((p) => p.key === st.unknown)) }
      return true
    }
    if (r.action === 'back' || r.action === 'left' || r.action === 'ok' || r.action === 'exe') { set({ step: 2 }); setSel(items.length - 1) }
    return true
  })

  const valueCell = (s: string) => <span style={{ fontFamily: 'var(--mono)', color: '#1b232c', fontSize: 12 }}>{s}</span>

  if (st.step === 0) {
    return (
      <div className="scroll">
        <div className="section-title">Choisir le type de calcul</div>
        <div className="list" style={{ paddingTop: 0 }}>
          <Row selected={sel === 0} chevron><span className="fin-ico">%</span><span>Intérêts simples<div className="fin-sub">I = P × r × n / base</div></span></Row>
          <Row selected={sel === 1} chevron><span className="fin-ico">↗</span><span>Intérêts composés<div className="fin-sub">Emprunts, épargne, versements réguliers</div></span></Row>
        </div>
      </div>
    )
  }
  if (st.step === 1) {
    return (
      <div className="scroll" ref={ref}>
        <div className="section-title">Quelle grandeur calculer ?</div>
        <div className="list" style={{ paddingTop: 0 }}>
          {params.map((p, i) => (
            <Row key={p.key} selected={i === sel} chevron>
              <span style={{ fontFamily: 'var(--mono)', fontWeight: 600, minWidth: 34 }}>{p.label}</span>
              <span style={{ color: '#6a7684', fontSize: 11.5 }}>{p.hint}</span>
            </Row>
          ))}
        </div>
      </div>
    )
  }
  if (st.step === 2) {
    return (
      <div className="scroll" ref={ref}>
        <div className="section-title">À calculer : {unknownParam.hint.toLowerCase()}</div>
        <div className="list" style={{ paddingTop: 0 }}>
          {items.filter((i) => i.kind !== 'go').map((it, i) => {
            if (it.kind === 'p') return (
              <Row key={i} selected={i === sel} value={valueCell(fmt(val(it.p), 10))}>
                <span style={{ fontFamily: 'var(--mono)', fontWeight: 600, minWidth: 34 }}>{it.p.label}</span>
                <span style={{ color: '#6a7684', fontSize: 11 }}>{it.p.hint}</span>
              </Row>
            )
            if (it.kind === 'base') return <Row key={i} selected={i === sel} value={valueCell(st.base + ' jours')}>Année de référence</Row>
            return <Row key={i} selected={i === sel} value={valueCell(st.begin ? 'Début de période' : 'Fin de période')}>Versements</Row>
          })}
        </div>
        <div style={{ padding: '2px 6px 8px' }}><Button selected={sel === items.length - 1} wide>Calculer {unknownParam.label}</Button></div>
      </div>
    )
  }
  const ok = isFinite(result)
  return (
    <div className="scroll">
      <div className="section-title">Résultat</div>
      <div className="fin-result">
        <div className="fin-res-label">{unknownParam.hint}</div>
        <div className="fin-res-val"><span>{unknownParam.label} =</span> {ok ? fmt(result, 10) : 'indéfini'}</div>
        {ok && st.mode === 'compound' && st.unknown === 'PMT' && <div className="fin-res-note">Total versé : {fmt(Math.abs(result * V.N), 10)}</div>}
        {ok && st.mode === 'compound' && st.unknown === 'N' && <div className="fin-res-note">Soit environ {fmt(result / V.PY, 4)} ans</div>}
        {!ok && <div className="fin-res-note">Aucune valeur ne satisfait ces données. Vérifiez les signes : l'argent reçu est positif, l'argent versé est négatif.</div>}
      </div>
      <div className="note">Convention : une somme versée (placement, remboursement) se saisit en négatif ; une somme reçue en positif.</div>
    </div>
  )
}
