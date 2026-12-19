import { useMemo, useState } from 'react'
import { useKeys, useOS } from '../os/os'
import { resolve } from '../os/keys'
import { Tabs, Banner, useKeepVisible } from '../os/ui'
import { usePersistent } from '../os/store'
import { PlotCanvas, drawAxes, drawCurve, drawDot, mapper, type Win } from '../os/plot'
import { useDataTable } from './data'
import { COLORS, fmt, evalNumber } from './shared'

const NAMES = ['X1', 'Y1', 'X2', 'Y2', 'X3', 'Y3']
const SC = [COLORS[0], COLORS[1], COLORS[2]]

type ModelId = 'lin' | 'prop' | 'quad' | 'cubic' | 'quart' | 'log' | 'expE' | 'expB' | 'pow' | 'trig' | 'logistic'
interface Model { id: ModelId; name: string; formula: string; params: string[] }
const MODELS: Model[] = [
  { id: 'lin', name: 'Linéaire', formula: 'y=a·x+b', params: ['a', 'b'] },
  { id: 'prop', name: 'Proportionnelle', formula: 'y=a·x', params: ['a'] },
  { id: 'quad', name: 'Quadratique', formula: 'y=a·x²+b·x+c', params: ['a', 'b', 'c'] },
  { id: 'cubic', name: 'Cubique', formula: 'y=a·x³+b·x²+c·x+d', params: ['a', 'b', 'c', 'd'] },
  { id: 'quart', name: 'Quartique', formula: 'y=a·x⁴+…+e', params: ['a', 'b', 'c', 'd', 'e'] },
  { id: 'log', name: 'Logarithmique', formula: 'y=a+b·ln(x)', params: ['a', 'b'] },
  { id: 'expE', name: 'Exponentielle', formula: 'y=a·e^(b·x)', params: ['a', 'b'] },
  { id: 'expB', name: 'Exponentielle (base)', formula: 'y=a·b^x', params: ['a', 'b'] },
  { id: 'pow', name: 'Puissance', formula: 'y=a·x^b', params: ['a', 'b'] },
  { id: 'trig', name: 'Trigonométrique', formula: 'y=a·sin(b·x+c)+d', params: ['a', 'b', 'c', 'd'] },
  { id: 'logistic', name: 'Logistique', formula: 'y=c/(1+a·e^(−b·x))', params: ['a', 'b', 'c'] },
]

function solve(A: number[][], b: number[]): number[] | null {
  const n = b.length
  const M = A.map((r, i) => [...r, b[i]])
  for (let c = 0; c < n; c++) {
    let p = c
    for (let r = c + 1; r < n; r++) if (Math.abs(M[r][c]) > Math.abs(M[p][c])) p = r
    if (Math.abs(M[p][c]) < 1e-14) return null
    ;[M[c], M[p]] = [M[p], M[c]]
    for (let r = 0; r < n; r++) if (r !== c) { const f = M[r][c] / M[c][c]; for (let k = c; k <= n; k++) M[r][k] -= f * M[c][k] }
  }
  return M.map((r, i) => r[n] / M[i][i])
}
function polyfit(xs: number[], ys: number[], deg: number, noConst = false): number[] | null {
  const m = noConst ? deg : deg + 1
  const pw = (x: number, j: number) => Math.pow(x, noConst ? deg - j : deg - j)
  const A = Array.from({ length: m }, (_, i) => Array.from({ length: m }, (_, j) => xs.reduce((s, x) => s + pw(x, i) * pw(x, j), 0)))
  const b = Array.from({ length: m }, (_, i) => xs.reduce((s, x, k) => s + pw(x, i) * ys[k], 0))
  return solve(A, b)
}
function lm(f: (x: number, p: number[]) => number, xs: number[], ys: number[], p0: number[]): number[] {
  let p = p0.slice(), lambda = 1e-3
  const sse = (q: number[]) => xs.reduce((s, x, i) => s + (ys[i] - f(x, q)) ** 2, 0)
  let cur = sse(p)
  for (let it = 0; it < 300; it++) {
    const J = xs.map((x) => p.map((_, j) => { const h = 1e-6 * Math.max(1, Math.abs(p[j])); const q = p.slice(); q[j] += h; return (f(x, q) - f(x, p)) / h }))
    const r = xs.map((x, i) => ys[i] - f(x, p))
    const n = p.length
    const JTJ = Array.from({ length: n }, (_, a) => Array.from({ length: n }, (_, b) => J.reduce((s, row) => s + row[a] * row[b], 0)))
    const JTr = Array.from({ length: n }, (_, a) => J.reduce((s, row, i) => s + row[a] * r[i], 0))
    let improved = false
    for (let t = 0; t < 10; t++) {
      const A = JTJ.map((row, i) => row.map((v, j) => v + (i === j ? lambda * (v || 1) : 0)))
      const d = solve(A, JTr)
      if (!d) { lambda *= 10; continue }
      const q = p.map((v, i) => v + d[i])
      const s = sse(q)
      if (isFinite(s) && s < cur) { p = q; cur = s; lambda /= 3; improved = true; break }
      lambda *= 4
    }
    if (!improved || cur < 1e-24) break
  }
  return p
}

export interface Fit { params: number[]; f: (x: number) => number; r?: number; r2: number }
export function fit(model: ModelId, xs: number[], ys: number[]): Fit | null {
  const n = xs.length
  if (n < 2) return null
  let params: number[] | null = null
  let f: (x: number) => number
  const mean = (a: number[]) => a.reduce((s, v) => s + v, 0) / a.length
  switch (model) {
    case 'lin': params = polyfit(xs, ys, 1); break
    case 'prop': { const sxx = xs.reduce((s, x) => s + x * x, 0); params = sxx ? [xs.reduce((s, x, i) => s + x * ys[i], 0) / sxx] : null; break }
    case 'quad': params = n >= 3 ? polyfit(xs, ys, 2) : null; break
    case 'cubic': params = n >= 4 ? polyfit(xs, ys, 3) : null; break
    case 'quart': params = n >= 5 ? polyfit(xs, ys, 4) : null; break
    case 'log': { if (xs.some((x) => x <= 0)) return null; const p = polyfit(xs.map(Math.log), ys, 1); params = p ? [p[1], p[0]] : null; break }
    case 'expE': case 'expB': {
      if (ys.some((y) => y <= 0)) return null
      const p = polyfit(xs, ys.map(Math.log), 1)
      params = p ? (model === 'expE' ? [Math.exp(p[1]), p[0]] : [Math.exp(p[1]), Math.exp(p[0])]) : null
      break
    }
    case 'pow': { if (xs.some((x) => x <= 0) || ys.some((y) => y <= 0)) return null; const p = polyfit(xs.map(Math.log), ys.map(Math.log), 1); params = p ? [Math.exp(p[1]), p[0]] : null; break }
    case 'trig': {
      if (n < 4) return null
      const ymax = Math.max(...ys), ymin = Math.min(...ys)
      const range = Math.max(...xs) - Math.min(...xs) || 1
      let best: number[] | null = null, bestS = Infinity
      const g = (x: number, p: number[]) => p[0] * Math.sin(p[1] * x + p[2]) + p[3]
      for (const per of [range, range / 2, range / 3, range * 2, range / 4]) {
        const p = lm(g, xs, ys, [(ymax - ymin) / 2, 2 * Math.PI / per, 0, mean(ys)])
        const s = xs.reduce((acc, x, i) => acc + (ys[i] - g(x, p)) ** 2, 0)
        if (s < bestS) { bestS = s; best = p }
      }
      params = best
      break
    }
    case 'logistic': {
      if (n < 3) return null
      const c0 = Math.max(...ys) * 1.1 || 1
      const g = (x: number, p: number[]) => p[2] / (1 + p[0] * Math.exp(-p[1] * x))
      params = lm(g, xs, ys, [c0 / Math.max(1e-6, ys[0]) - 1 || 1, 0.5, c0])
      break
    }
  }
  if (!params || params.some((v) => !isFinite(v))) return null
  const P = params
  switch (model) {
    case 'lin': f = (x) => P[0] * x + P[1]; break
    case 'prop': f = (x) => P[0] * x; break
    case 'quad': case 'cubic': case 'quart': f = (x) => P.reduce((s, c) => s * x + c, 0); break
    case 'log': f = (x) => P[0] + P[1] * Math.log(x); break
    case 'expE': f = (x) => P[0] * Math.exp(P[1] * x); break
    case 'expB': f = (x) => P[0] * Math.pow(P[1], x); break
    case 'pow': f = (x) => P[0] * Math.pow(x, P[1]); break
    case 'trig': f = (x) => P[0] * Math.sin(P[1] * x + P[2]) + P[3]; break
    default: f = (x) => P[2] / (1 + P[0] * Math.exp(-P[1] * x))
  }
  const my = mean(ys)
  const sst = ys.reduce((s, y) => s + (y - my) ** 2, 0)
  const sse = xs.reduce((s, x, i) => s + (ys[i] - f(x)) ** 2, 0)
  const r2 = sst ? 1 - sse / sst : 1
  let r: number | undefined
  if (model === 'lin') {
    const mx = mean(xs)
    const sxy = xs.reduce((s, x, i) => s + (x - mx) * (ys[i] - my), 0)
    const sxx = xs.reduce((s, x) => s + (x - mx) ** 2, 0)
    r = sxx && sst ? sxy / Math.sqrt(sxx * sst) : NaN
  }
  return { params, f, r, r2: model === 'lin' && r != null ? r * r : r2 }
}

export default function Regressions() {
  const os = useOS()
  const [tab, setTab] = useState(0)
  const [tabFocus, setTabFocus] = useState(false)
  const table = useDataTable('reg:data', NAMES, [SC[0], SC[0], SC[1], SC[1], SC[2], SC[2]])
  const [models, setModels] = usePersistent<ModelId[]>('reg:models', ['lin', 'lin', 'lin'])
  const [cur, setCur] = useState({ s: 0, i: 0, onCurve: false, x: 0 })
  const [srow, setSrow] = useState(0)
  const [pred, setPred] = useState<string | null>(null)
  const statRef = useKeepVisible(srow)

  const series = useMemo(() => [0, 1, 2].map((k) => {
    const X = table.data[2 * k], Y = table.data[2 * k + 1]
    const pts: { x: number; y: number }[] = []
    for (let i = 0; i < Math.max(X.length, Y.length); i++) if (X[i] != null && Y[i] != null) pts.push({ x: X[i]!, y: Y[i]! })
    return pts
  }), [table.data])
  const active = [0, 1, 2].filter((k) => series[k].length >= 1)
  const fits = useMemo(() => [0, 1, 2].map((k) => fit(models[k], series[k].map((p) => p.x), series[k].map((p) => p.y))), [series, models])

  function chooseModel(k: number) {
    os.openMenu({ title: `Modèle X${k + 1}/Y${k + 1}`, items: MODELS.map((m) => ({ label: m.name, hint: m.formula, run: () => setModels(models.map((x, i) => (i === k ? m.id : x))) })) })
  }

  useKeys((ev) => {
    const r = resolve(ev, 'nav')
    if (tabFocus) {
      if (r.action === 'left') setTab(Math.max(0, tab - 1))
      else if (r.action === 'right') setTab(Math.min(2, tab + 1))
      else if (r.action === 'down' || r.action === 'ok' || r.action === 'exe') setTabFocus(false)
      else if (r.action === 'back') return false
      return true
    }
    if (tab === 0) {
      const h = table.handle(ev)
      if (h === 'top') { setTabFocus(true); return true }
      if (h) return true
      if (r.action === 'back') { setTabFocus(true); return true }
      return false
    }
    if (r.action === 'back') { if (pred) { setPred(null); return true } setTabFocus(true); return true }
    if (!active.length) { if (r.action === 'up') setTabFocus(true); return true }
    const si = Math.min(cur.s, active.length - 1), k = active[si]
    if (tab === 1) {
      if (r.action === 'toolbox' || r.action === 'ok' || r.action === 'exe') {
        os.openMenu({ title: 'Régression', items: [
          { label: 'Choisir le modèle', hint: MODELS.find((m) => m.id === models[k])!.name, run: () => chooseModel(k) },
          { label: 'Prédiction y(x)', run: () => os.prompt('x =', '', (v) => { try { const x = evalNumber(v); const F = fits[k]; if (!F) throw 0; setPred(`y(${fmt(x)}) = ${fmt(F.f(x))}`); setCur({ ...cur, onCurve: true, x }) } catch { os.toast('Calcul impossible') } }) },
          { label: cur.onCurve ? 'Suivre les points' : 'Suivre la courbe', run: () => setCur({ ...cur, onCurve: !cur.onCurve, x: series[k][Math.min(cur.i, series[k].length - 1)]?.x ?? 0 }) },
        ] })
        return true
      }
      const pts = series[k]
      if (r.action === 'left' || r.action === 'right') {
        const d = r.action === 'left' ? -1 : 1
        if (cur.onCurve) { const xs = pts.map((p) => p.x); const span = (Math.max(...xs) - Math.min(...xs)) || 1; setCur({ ...cur, x: cur.x + d * span / 60 }) }
        else setCur({ ...cur, i: Math.max(0, Math.min(pts.length - 1, cur.i + d)) })
        setPred(null)
        return true
      }
      if (r.action === 'up') { if (si === 0) setTabFocus(true); else setCur({ ...cur, s: si - 1, i: 0 }); return true }
      if (r.action === 'down') { setCur({ ...cur, s: Math.min(active.length - 1, si + 1), i: 0 }); return true }
      return true
    }
    if (r.action === 'up') { if (srow === 0) setTabFocus(true); else setSrow(srow - 1); return true }
    if (r.action === 'down') { setSrow(srow + 1); return true }
    if (r.action === 'ok' || r.action === 'exe' || r.action === 'toolbox') { chooseModel(active[0]); return true }
    return true
  })

  const tabs = <Tabs tabs={['Données', 'Graphique', 'Stats']} active={tab} focused={tabFocus} />
  if (tab === 0) return <>{tabs}{table.render(!tabFocus)}</>
  if (!active.length) return <>{tabs}<div className="empty">Aucune donnée.<br />Saisissez des couples (x ; y) dans l'onglet Données.</div></>

  const si = Math.min(cur.s, active.length - 1), k = active[si]
  if (tab === 2) {
    const rows: { label: string; vals: string[] }[] = []
    const mean = (a: number[]) => a.reduce((s, v) => s + v, 0) / a.length
    const get = (f: (kk: number) => string) => active.map(f)
    rows.push({ label: 'Modèle', vals: get((kk) => MODELS.find((m) => m.id === models[kk])!.name) })
    rows.push({ label: 'Équation', vals: get((kk) => MODELS.find((m) => m.id === models[kk])!.formula) })
    const maxP = Math.max(...active.map((kk) => MODELS.find((m) => m.id === models[kk])!.params.length))
    for (let j = 0; j < maxP; j++) rows.push({ label: 'abcde'[j], vals: get((kk) => { const F = fits[kk]; return F && j < F.params.length ? fmt(F.params[j]) : '' }) })
    rows.push({ label: 'r', vals: get((kk) => (fits[kk]?.r != null ? fmt(fits[kk]!.r!) : '')) })
    rows.push({ label: 'r²', vals: get((kk) => (fits[kk] ? fmt(fits[kk]!.r2) : '')) })
    rows.push({ label: 'Nombre de points', vals: get((kk) => String(series[kk].length)) })
    rows.push({ label: 'Moyenne x̄', vals: get((kk) => fmt(mean(series[kk].map((p) => p.x)))) })
    rows.push({ label: 'Moyenne ȳ', vals: get((kk) => fmt(mean(series[kk].map((p) => p.y)))) })
    rows.push({ label: 'Écart type σx', vals: get((kk) => { const xs = series[kk].map((p) => p.x), m = mean(xs); return fmt(Math.sqrt(xs.reduce((s, x) => s + (x - m) ** 2, 0) / xs.length)) }) })
    rows.push({ label: 'Écart type σy', vals: get((kk) => { const ys = series[kk].map((p) => p.y), m = mean(ys); return fmt(Math.sqrt(ys.reduce((s, y) => s + (y - m) ** 2, 0) / ys.length)) }) })
    rows.push({ label: 'Covariance', vals: get((kk) => { const P = series[kk], mx = mean(P.map((p) => p.x)), my = mean(P.map((p) => p.y)); return fmt(P.reduce((s, p) => s + (p.x - mx) * (p.y - my), 0) / P.length) }) })
    rows.push({ label: 'Σx', vals: get((kk) => fmt(series[kk].reduce((s, p) => s + p.x, 0))) })
    rows.push({ label: 'Σy', vals: get((kk) => fmt(series[kk].reduce((s, p) => s + p.y, 0))) })
    rows.push({ label: 'Σxy', vals: get((kk) => fmt(series[kk].reduce((s, p) => s + p.x * p.y, 0))) })
    const sr = Math.min(srow, rows.length - 1)
    return (
      <>
        {tabs}
        <div className="scroll" ref={statRef}>
          <div className="stat-grid" style={{ gridTemplateColumns: `1.15fr repeat(${active.length}, 1fr)` }}>
            <div className="th" />
            {active.map((kk) => <div key={kk} className="th" style={{ color: SC[kk] }}>X{kk + 1}/Y{kk + 1}</div>)}
            {rows.map((row, i) => (
              <div key={row.label} style={{ display: 'contents' }}>
                <div className={'td lab' + (i === sr && !tabFocus ? ' cell-sel' : '')}>{row.label}</div>
                {row.vals.map((v, j) => <div key={j} className={'td' + (i === sr && !tabFocus ? ' cell-sel' : '')} style={{ fontSize: v.length > 12 ? 9.5 : undefined }}>{v}</div>)}
              </div>
            ))}
          </div>
        </div>
      </>
    )
  }

  const all = active.flatMap((kk) => series[kk])
  const xs = all.map((p) => p.x), ys = all.map((p) => p.y)
  const x0 = Math.min(...xs), x1 = Math.max(...xs), y0 = Math.min(...ys), y1 = Math.max(...ys)
  const px = (x1 - x0 || 2) * 0.12, py = (y1 - y0 || 2) * 0.18
  const win: Win = { xmin: x0 - px, xmax: x1 + px, ymin: y0 - py, ymax: y1 + py }
  const pts = series[k]
  const F = fits[k]
  const i = Math.min(cur.i, pts.length - 1)
  const banner = pred ? <span>{pred}</span> : cur.onCurve && F
    ? <><span><b>x=</b>{fmt(cur.x)}</span><span><b>y=</b>{fmt(F.f(cur.x))}</span><span style={{ color: SC[k] }}>{MODELS.find((m) => m.id === models[k])!.name}</span></>
    : <><span><b>x=</b>{fmt(pts[i].x)}</span><span><b>y=</b>{fmt(pts[i].y)}</span><span style={{ color: SC[k] }}>{F ? MODELS.find((m) => m.id === models[k])!.formula : 'Ajustement impossible'}</span></>
  return (
    <>
      {tabs}
      <PlotCanvas deps={[series, fits, cur, pred]} draw={(ctx, w, h) => {
        drawAxes(ctx, win, w, h)
        const { X, Y } = mapper(win, w, h)
        active.forEach((kk) => {
          const Fk = fits[kk]
          if (Fk) drawCurve(ctx, Fk.f, win, w, h, SC[kk], 1.5)
          for (const p of series[kk]) drawDot(ctx, X(p.x), Y(p.y), SC[kk], 2.6, true)
        })
        const [cx, cy] = cur.onCurve && F ? [cur.x, F.f(cur.x)] : [pts[i].x, pts[i].y]
        ctx.strokeStyle = '#1b232c'; ctx.lineWidth = 1.5
        ctx.beginPath(); ctx.arc(X(cx), Y(cy), 5, 0, 7); ctx.stroke()
      }} />
      <Banner>{banner}</Banner>
    </>
  )
}
