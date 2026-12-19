import { useState } from 'react'
import { useKeys, useOS } from '../os/os'
import { resolve } from '../os/keys'
import { Row, Button, useKeepVisible, Tabs } from '../os/ui'
import { usePersistent } from '../os/store'
import { PlotCanvas, drawAxes, mapper, type Win } from '../os/plot'
import * as S from '../math/special'
import { useDataTable } from './data'
import { evalNumber, fmt } from './shared'

type Alt = 'ne' | 'lt' | 'gt'
interface Field { key: string; label: string; hint: string; def: number; ok?: (v: number) => boolean }
interface Kind { id: string; name: string; test: boolean; fields: Field[]; table?: boolean }

const posInt = (v: number) => Number.isInteger(v) && v >= 1
const nonNegInt = (v: number) => Number.isInteger(v) && v >= 0
const pos = (v: number) => v > 0
const level = (v: number) => v > 0 && v < 1

const F = {
  p0: { key: 'p0', label: 'p₀', hint: 'Proportion sous H₀', def: 0.5, ok: level },
  mu0: { key: 'mu0', label: 'μ₀', hint: 'Moyenne sous H₀', def: 0 },
  x: { key: 'x', label: 'x', hint: 'Nombre de succès', def: 52, ok: nonNegInt },
  n: { key: 'n', label: 'n', hint: "Taille de l'échantillon", def: 100, ok: posInt },
  x1: { key: 'x1', label: 'x₁', hint: 'Succès échantillon 1', def: 40, ok: nonNegInt },
  n1: { key: 'n1', label: 'n₁', hint: 'Taille échantillon 1', def: 100, ok: posInt },
  x2: { key: 'x2', label: 'x₂', hint: 'Succès échantillon 2', def: 52, ok: nonNegInt },
  n2: { key: 'n2', label: 'n₂', hint: 'Taille échantillon 2', def: 110, ok: posInt },
  xb: { key: 'xb', label: 'x̄', hint: "Moyenne de l'échantillon", def: 10.4 },
  sig: { key: 'sig', label: 'σ', hint: 'Écart type de la population', def: 2, ok: pos },
  s: { key: 's', label: 's', hint: "Écart type de l'échantillon", def: 2, ok: pos },
  xb1: { key: 'xb1', label: 'x̄₁', hint: 'Moyenne échantillon 1', def: 12 },
  xb2: { key: 'xb2', label: 'x̄₂', hint: 'Moyenne échantillon 2', def: 11 },
  sig1: { key: 'sig1', label: 'σ₁', hint: 'Écart type population 1', def: 2, ok: pos },
  sig2: { key: 'sig2', label: 'σ₂', hint: 'Écart type population 2', def: 2.5, ok: pos },
  s1: { key: 's1', label: 's₁', hint: 'Écart type échantillon 1', def: 2, ok: pos },
  s2: { key: 's2', label: 's₂', hint: 'Écart type échantillon 2', def: 2.5, ok: pos },
  ns1: { key: 'n1', label: 'n₁', hint: 'Taille échantillon 1', def: 30, ok: posInt },
  ns2: { key: 'n2', label: 'n₂', hint: 'Taille échantillon 2', def: 35, ok: posInt },
  nm: { key: 'n', label: 'n', hint: "Taille de l'échantillon", def: 25, ok: posInt },
} satisfies Record<string, Field>

const KINDS: Kind[] = [
  { id: 'p1', name: 'Une proportion', test: true, fields: [F.p0, F.x, F.n] },
  { id: 'p2', name: 'Deux proportions', test: true, fields: [F.x1, F.n1, F.x2, F.n2] },
  { id: 'z1', name: 'Une moyenne, σ connu', test: true, fields: [F.mu0, F.xb, F.sig, F.nm] },
  { id: 't1', name: 'Une moyenne, σ inconnu', test: true, fields: [F.mu0, F.xb, F.s, F.nm] },
  { id: 'z2', name: 'Deux moyennes, σ connus', test: true, fields: [F.xb1, F.sig1, F.ns1, F.xb2, F.sig2, F.ns2] },
  { id: 't2', name: 'Deux moyennes, σ inconnus', test: true, fields: [F.xb1, F.s1, F.ns1, F.xb2, F.s2, F.ns2] },
  { id: 'chi', name: "Khi-deux d'adéquation", test: true, fields: [], table: true },
  { id: 'ip1', name: 'Une proportion', test: false, fields: [F.x, F.n] },
  { id: 'ip2', name: 'Deux proportions', test: false, fields: [F.x1, F.n1, F.x2, F.n2] },
  { id: 'iz1', name: 'Une moyenne, σ connu', test: false, fields: [F.xb, F.sig, F.nm] },
  { id: 'it1', name: 'Une moyenne, σ inconnu', test: false, fields: [F.xb, F.s, F.nm] },
  { id: 'iz2', name: 'Deux moyennes, σ connus', test: false, fields: [F.xb1, F.sig1, F.ns1, F.xb2, F.sig2, F.ns2] },
  { id: 'it2', name: 'Deux moyennes, σ inconnus', test: false, fields: [F.xb1, F.s1, F.ns1, F.xb2, F.s2, F.ns2] },
]

const ALT_SYM: Record<Alt, string> = { ne: '≠', lt: '<', gt: '>' }

interface Result {
  rows: [string, string][]
  dist: 'z' | 't' | 'chi'; df: number
  stat?: number; alt?: Alt
  lo?: number; hi?: number; est?: number
  reject?: boolean; error?: string
}

function compute(k: Kind, v: Record<string, number>, alt: Alt, alpha: number, conf: number, table?: { obs: number[]; exp: number[] }): Result {
  const pv = (stat: number, cdf: (x: number) => number) => alt === 'lt' ? cdf(stat) : alt === 'gt' ? 1 - cdf(stat) : 2 * Math.min(cdf(stat), 1 - cdf(stat))
  const welch = (a: number, na: number, b: number, nb: number) => { const A = a * a / na, B = b * b / nb; return (A + B) ** 2 / (A * A / (na - 1) + B * B / (nb - 1)) }
  const zc = S.invNorm(1 - (1 - conf) / 2)
  const H = (param: string, val: string) => [['H₀', `${param} = ${val}`], ['Hₐ', `${param} ${ALT_SYM[alt]} ${val}`]] as [string, string][]
  const test = (stat: number, dist: 'z' | 't', df: number, extra: [string, string][], h: [string, string][]): Result => {
    const cdf = dist === 'z' ? (x: number) => S.normCdf(x) : (x: number) => S.studentCdf(x, df)
    const p = pv(stat, cdf)
    const reject = p < alpha
    const rows: [string, string][] = [...h, [dist === 'z' ? 'z' : 't', fmt(stat, 7)], ['p-valeur', fmt(p, 7)]]
    if (dist === 't') rows.push(['ddl', fmt(df, 6)])
    rows.push(...extra, ['Conclusion', reject ? `H₀ rejetée (α = ${fmt(alpha)})` : `H₀ non rejetée (α = ${fmt(alpha)})`])
    return { rows, dist, df, stat, alt, reject }
  }
  const ci = (est: number, me: number, dist: 'z' | 't', df: number, extra: [string, string][]): Result => ({
    rows: [['Niveau de confiance', fmt(conf * 100) + ' %'], ['Estimation', fmt(est, 7)], ['Marge d\'erreur', fmt(me, 7)], ['Borne inférieure', fmt(est - me, 7)], ['Borne supérieure', fmt(est + me, 7)], ...extra],
    dist, df, lo: est - me, hi: est + me, est,
  })
  const bad = (msg: string): Result => ({ rows: [], dist: 'z', df: 0, error: msg })
  switch (k.id) {
    case 'p1': {
      if (v.x > v.n) return bad('x doit être ≤ n')
      const ph = v.x / v.n
      return test((ph - v.p0) / Math.sqrt(v.p0 * (1 - v.p0) / v.n), 'z', 0, [['p̂', fmt(ph, 7)]], H('p', fmt(v.p0)))
    }
    case 'p2': {
      if (v.x1 > v.n1 || v.x2 > v.n2) return bad('xᵢ doit être ≤ nᵢ')
      const p1 = v.x1 / v.n1, p2 = v.x2 / v.n2, pp = (v.x1 + v.x2) / (v.n1 + v.n2)
      const se = Math.sqrt(pp * (1 - pp) * (1 / v.n1 + 1 / v.n2))
      if (!se) return bad('Proportion commune égale à 0 ou 1')
      return test((p1 - p2) / se, 'z', 0, [['p̂₁', fmt(p1, 7)], ['p̂₂', fmt(p2, 7)], ['p̂ commune', fmt(pp, 7)]], H('p₁ − p₂', '0'))
    }
    case 'z1': return test((v.xb - v.mu0) / (v.sig / Math.sqrt(v.n)), 'z', 0, [], H('μ', fmt(v.mu0)))
    case 't1': if (v.n < 2) return bad('n doit être ≥ 2'); return test((v.xb - v.mu0) / (v.s / Math.sqrt(v.n)), 't', v.n - 1, [], H('μ', fmt(v.mu0)))
    case 'z2': return test((v.xb1 - v.xb2) / Math.sqrt(v.sig1 ** 2 / v.n1 + v.sig2 ** 2 / v.n2), 'z', 0, [], H('μ₁ − μ₂', '0'))
    case 't2': {
      if (v.n1 < 2 || v.n2 < 2) return bad('nᵢ doit être ≥ 2')
      return test((v.xb1 - v.xb2) / Math.sqrt(v.s1 ** 2 / v.n1 + v.s2 ** 2 / v.n2), 't', welch(v.s1, v.n1, v.s2, v.n2), [], H('μ₁ − μ₂', '0'))
    }
    case 'chi': {
      const { obs, exp } = table!
      if (obs.length < 2) return bad('Au moins 2 catégories')
      if (exp.some((e) => !(e > 0))) return bad('Effectifs théoriques > 0')
      let chi = 0
      for (let i = 0; i < obs.length; i++) chi += (obs[i] - exp[i]) ** 2 / exp[i]
      const df = obs.length - 1
      const p = 1 - S.chi2Cdf(chi, df)
      const reject = p < alpha
      return { rows: [['χ²', fmt(chi, 7)], ['p-valeur', fmt(p, 7)], ['ddl', String(df)], ['Catégories', String(obs.length)], ['Conclusion', reject ? `H₀ rejetée (α = ${fmt(alpha)})` : `H₀ non rejetée (α = ${fmt(alpha)})`]], dist: 'chi', df, stat: chi, alt: 'gt', reject }
    }
    case 'ip1': {
      if (v.x > v.n) return bad('x doit être ≤ n')
      const ph = v.x / v.n
      return ci(ph, zc * Math.sqrt(ph * (1 - ph) / v.n), 'z', 0, [['z*', fmt(zc, 7)], ['n', String(v.n)]])
    }
    case 'ip2': {
      if (v.x1 > v.n1 || v.x2 > v.n2) return bad('xᵢ doit être ≤ nᵢ')
      const p1 = v.x1 / v.n1, p2 = v.x2 / v.n2
      return ci(p1 - p2, zc * Math.sqrt(p1 * (1 - p1) / v.n1 + p2 * (1 - p2) / v.n2), 'z', 0, [['z*', fmt(zc, 7)], ['p̂₁', fmt(p1, 7)], ['p̂₂', fmt(p2, 7)]])
    }
    case 'iz1': return ci(v.xb, zc * v.sig / Math.sqrt(v.n), 'z', 0, [['z*', fmt(zc, 7)]])
    case 'it1': {
      if (v.n < 2) return bad('n doit être ≥ 2')
      const tc = S.invert((x) => S.studentCdf(x, v.n - 1), 1 - (1 - conf) / 2, 0, 50)
      return ci(v.xb, tc * v.s / Math.sqrt(v.n), 't', v.n - 1, [['t*', fmt(tc, 7)], ['ddl', String(v.n - 1)]])
    }
    case 'iz2': return ci(v.xb1 - v.xb2, zc * Math.sqrt(v.sig1 ** 2 / v.n1 + v.sig2 ** 2 / v.n2), 'z', 0, [['z*', fmt(zc, 7)]])
    case 'it2': {
      if (v.n1 < 2 || v.n2 < 2) return bad('nᵢ doit être ≥ 2')
      const df = welch(v.s1, v.n1, v.s2, v.n2)
      const tc = S.invert((x) => S.studentCdf(x, df), 1 - (1 - conf) / 2, 0, 50)
      return ci(v.xb1 - v.xb2, tc * Math.sqrt(v.s1 ** 2 / v.n1 + v.s2 ** 2 / v.n2), 't', df, [['t*', fmt(tc, 7)], ['ddl', fmt(df, 6)]])
    }
  }
  return bad('?')
}

export default function Inference() {
  const os = useOS()
  const [st, setSt] = usePersistent('inf:state', { kind: 0, step: 0 as 0 | 1 | 2, vals: {} as Record<string, Record<string, number>>, alt: 'ne' as Alt, alpha: 0.05, conf: 0.95 })
  const [sel, setSel] = useState(0)
  const [tab, setTab] = useState(0)
  const [tabFocus, setTabFocus] = useState(false)
  const ref = useKeepVisible(sel)
  const table = useDataTable('inf:chi', ['Obs', 'Théo'], ['#0d7c72', '#e8604c'])
  const k = KINDS[st.kind]
  const v: Record<string, number> = {}
  for (const f of k.fields) v[f.key] = st.vals[k.id]?.[f.key] ?? f.def
  const set = (p: Partial<typeof st>) => setSt({ ...st, ...p })

  // lignes de l'écran de saisie
  type Item = { kind: 'field'; f: Field } | { kind: 'alt' } | { kind: 'alpha' } | { kind: 'conf' } | { kind: 'go' }
  const items: Item[] = [...k.fields.map((f) => ({ kind: 'field' as const, f }))]
  if (k.test && !k.table) items.push({ kind: 'alt' })
  items.push(k.test ? { kind: 'alpha' } : { kind: 'conf' })
  items.push({ kind: 'go' })

  const chiData = () => {
    const obs: number[] = [], exp: number[] = []
    const n = Math.max(table.data[0].length, table.data[1].length)
    for (let i = 0; i < n; i++) { const o = table.data[0][i], e = table.data[1][i]; if (o != null && e != null) { obs.push(o); exp.push(e) } }
    return { obs, exp }
  }
  const res = st.step === 2 ? compute(k, v, st.alt, st.alpha, st.conf, k.table ? chiData() : undefined) : null

  function editItem(it: Item) {
    if (it.kind === 'go') {
      const r = compute(k, v, st.alt, st.alpha, st.conf, k.table ? chiData() : undefined)
      if (r.error) { os.toast(r.error); return }
      set({ step: 2 }); setSel(0); setTab(0); setTabFocus(false); return
    }
    if (it.kind === 'alt') {
      os.openMenu({ title: 'Hypothèse alternative', items: (['ne', 'lt', 'gt'] as Alt[]).map((a) => ({ label: `Hₐ : paramètre ${ALT_SYM[a]} valeur`, run: () => set({ alt: a }) })) })
      return
    }
    const cur = it.kind === 'field' ? v[it.f.key] : it.kind === 'alpha' ? st.alpha : st.conf
    const title = it.kind === 'field' ? `${it.f.label} — ${it.f.hint}` : it.kind === 'alpha' ? 'Seuil α' : 'Niveau de confiance C'
    os.prompt(title, fmt(cur, 10), (txt) => {
      try {
        const x = evalNumber(txt)
        if (it.kind === 'field') {
          if (it.f.ok && !it.f.ok(x)) throw 0
          set({ vals: { ...st.vals, [k.id]: { ...v, [it.f.key]: x } } })
        } else {
          if (!level(x)) throw 0
          set(it.kind === 'alpha' ? { alpha: x } : { conf: x })
        }
      } catch { os.toast('Valeur non autorisée') }
    })
  }

  useKeys((ev) => {
    const r = resolve(ev, 'nav')
    if (st.step === 0) {
      if (r.action === 'up') setSel(Math.max(0, sel - 1))
      else if (r.action === 'down') setSel(Math.min(KINDS.length - 1, sel + 1))
      else if (r.action === 'ok' || r.action === 'exe' || r.action === 'right') { setSt({ ...st, kind: sel, step: 1 }); setSel(0); setTab(0); setTabFocus(false) }
      else return false
      return true
    }
    if (st.step === 1) {
      if (k.table) {
        if (tabFocus) {
          if (r.action === 'left') setTab(0)
          else if (r.action === 'right') setTab(1)
          else if (r.action === 'down' || r.action === 'ok' || r.action === 'exe') setTabFocus(false)
          else if (r.action === 'back') { set({ step: 0 }); setSel(st.kind) }
          return true
        }
        if (tab === 0) {
          const h = table.handle(ev)
          if (h === 'top') { setTabFocus(true); return true }
          if (h) return true
          if (r.action === 'back') { setTabFocus(true); return true }
          return true
        }
      }
      const n = items.length
      if (r.action === 'up') { if (sel === 0 && k.table) setTabFocus(true); else setSel(Math.max(0, sel - 1)) }
      else if (r.action === 'down') setSel(Math.min(n - 1, sel + 1))
      else if (r.action === 'ok' || r.action === 'exe') editItem(items[Math.min(sel, n - 1)])
      else if (r.action === 'text' && items[sel]?.kind !== 'go') editItem(items[sel])
      else if (r.action === 'back') { set({ step: 0 }); setSel(st.kind) }
      return true
    }
    if (r.action === 'back' || r.action === 'left') { set({ step: 1 }); setSel(items.length - 1); return true }
    if (r.action === 'up') setSel(Math.max(0, sel - 1))
    else if (r.action === 'down') setSel(Math.min((res?.rows.length ?? 1) - 1, sel + 1))
    return true
  })

  if (st.step === 0) {
    let firstCi = KINDS.findIndex((x) => !x.test)
    return (
      <div className="scroll" ref={ref}>
        <div className="section-title">Tests d'hypothèse</div>
        <div className="list" style={{ paddingTop: 0 }}>
          {KINDS.slice(0, firstCi).map((x, i) => <Row key={x.id} selected={i === sel} chevron>{x.name}</Row>)}
        </div>
        <div className="section-title">Intervalles de confiance</div>
        <div className="list" style={{ paddingTop: 0 }}>
          {KINDS.slice(firstCi).map((x, i) => <Row key={x.id} selected={i + firstCi === sel} chevron>{x.name}</Row>)}
        </div>
      </div>
    )
  }

  if (st.step === 1) {
    const sub = (k.test ? 'Test — ' : 'Intervalle — ') + k.name.toLowerCase()
    const list = (
      <div className="scroll" ref={ref}>
        {!k.table && <div className="section-title">{sub}</div>}
        <div className="list" style={k.table ? undefined : { paddingTop: 0 }}>
          {items.filter((i) => i.kind !== 'go').map((it, i) => {
            const val = it.kind === 'field' ? fmt(v[it.f.key], 10) : it.kind === 'alt' ? `≠ < >`.replace(ALT_SYM[st.alt], `[${ALT_SYM[st.alt]}]`) : it.kind === 'alpha' ? fmt(st.alpha) : fmt(st.conf)
            const label = it.kind === 'field' ? it.f.label : it.kind === 'alt' ? 'Hₐ' : it.kind === 'alpha' ? 'α' : 'C'
            const hint = it.kind === 'field' ? it.f.hint : it.kind === 'alt' ? 'Hypothèse alternative' : it.kind === 'alpha' ? 'Seuil de signification' : 'Niveau de confiance'
            return (
              <Row key={i} selected={!tabFocus && i === sel} value={<span style={{ fontFamily: 'var(--mono)', color: '#1b232c', fontSize: 12 }}>{val}</span>}>
                <span style={{ fontFamily: 'var(--mono)', fontWeight: 600, minWidth: 18 }}>{label}</span>
                <span style={{ color: '#6a7684', fontSize: 11 }}>{hint}</span>
              </Row>
            )
          })}
        </div>
        <div style={{ padding: '4px 6px 8px' }}><Button selected={!tabFocus && sel === items.length - 1} wide>Calculer</Button></div>
      </div>
    )
    if (!k.table) return list
    return (
      <>
        <Tabs tabs={['Données', 'Paramètres']} active={tab} focused={tabFocus} />
        {tab === 0 ? table.render(!tabFocus) : list}
      </>
    )
  }

  // résultats
  const R = res!
  if (R.error) return <div className="empty">{R.error}</div>
  return (
    <>
      <div style={{ height: 92, display: 'flex', flexDirection: 'column', borderBottom: '1px solid var(--line)' }}>
        <PlotCanvas deps={[JSON.stringify(R.rows)]} draw={(ctx, w, h) => {
          if (R.stat !== undefined) {
            const pdf = R.dist === 'z' ? (x: number) => S.normPdf(x) : R.dist === 't' ? (x: number) => S.studentPdf(x, R.df) : (x: number) => S.chi2Pdf(x, R.df)
            let xmin = -4, xmax = 4
            if (R.dist === 'chi') { xmin = -0.5; xmax = Math.max(R.df + 4 * Math.sqrt(2 * R.df), R.stat * 1.15, 6) }
            else { const m = Math.max(4, Math.abs(R.stat) * 1.15); xmin = -m; xmax = m }
            let ymax = 0
            for (let i = 0; i <= 200; i++) { const y = pdf(xmin + (xmax - xmin) * i / 200); if (isFinite(y)) ymax = Math.max(ymax, y) }
            ymax = Math.min(ymax, 1.2)
            const win: Win = { xmin, xmax, ymin: -ymax * 0.1, ymax: ymax * 1.15 }
            drawAxes(ctx, win, w, h, { xLabelsOnly: true, grid: false })
            const { X, Y } = mapper(win, w, h)
            const s = R.stat
            const inTail = (x: number) => R.alt === 'lt' ? x <= s : R.alt === 'gt' ? x >= s : Math.abs(x) >= Math.abs(s)
            ctx.fillStyle = '#e8604c66'
            for (let i = 0; i < w; i++) { const x = win.xmin + (win.xmax - win.xmin) * (i + 0.5) / w; if (inTail(x)) { const y = Math.min(pdf(x), ymax * 1.15); ctx.fillRect(i, Y(y), 1, Y(0) - Y(y)) } }
            ctx.strokeStyle = '#0d7c72'; ctx.lineWidth = 1.8; ctx.beginPath()
            for (let i = 0; i <= w; i++) { const x = win.xmin + (win.xmax - win.xmin) * i / w; const y = Math.min(pdf(x), ymax * 1.15); if (i) ctx.lineTo(i, Y(y)); else ctx.moveTo(i, Y(y)) }
            ctx.stroke()
            ctx.strokeStyle = '#e8604c'; ctx.lineWidth = 1; ctx.setLineDash([3, 2]); ctx.beginPath(); ctx.moveTo(X(s), 2); ctx.lineTo(X(s), Y(0)); ctx.stroke(); ctx.setLineDash([])
          } else if (R.lo !== undefined && R.hi !== undefined && R.est !== undefined) {
            const m = (R.hi - R.lo) || 1
            const win: Win = { xmin: R.lo - m * 0.6, xmax: R.hi + m * 0.6, ymin: -1, ymax: 1 }
            const { X } = mapper(win, w, h)
            ctx.strokeStyle = '#b6c0cb'; ctx.lineWidth = 1; ctx.beginPath(); ctx.moveTo(0, h / 2); ctx.lineTo(w, h / 2); ctx.stroke()
            ctx.strokeStyle = '#0d7c72'; ctx.lineWidth = 3; ctx.beginPath(); ctx.moveTo(X(R.lo), h / 2); ctx.lineTo(X(R.hi), h / 2); ctx.stroke()
            ctx.lineWidth = 2
            for (const b of [R.lo, R.hi]) { ctx.beginPath(); ctx.moveTo(X(b), h / 2 - 9); ctx.lineTo(X(b), h / 2 + 9); ctx.stroke() }
            ctx.fillStyle = '#e8604c'; ctx.beginPath(); ctx.arc(X(R.est), h / 2, 4, 0, 7); ctx.fill()
            ctx.fillStyle = '#4d5866'; ctx.font = '10px "IBM Plex Mono", monospace'; ctx.textAlign = 'center'
            ctx.fillText(fmt(R.lo, 5), X(R.lo), h / 2 + 22); ctx.fillText(fmt(R.hi, 5), X(R.hi), h / 2 + 22)
            ctx.fillText(fmt(R.est, 5), X(R.est), h / 2 - 14)
          }
        }} />
      </div>
      <div className="scroll" ref={ref}>
        <div className="list">
          {R.rows.map(([a, b], i) => (
            <Row key={i} selected={i === sel} value={<span style={{ fontFamily: 'var(--mono)', color: a === 'Conclusion' ? (R.reject ? 'var(--coral)' : 'var(--teal-d)') : '#1b232c', fontSize: 11.5 }}>{b}</span>}>{a}</Row>
          ))}
        </div>
      </div>
    </>
  )
}
