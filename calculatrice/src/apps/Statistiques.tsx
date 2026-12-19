import { useMemo, useState } from 'react'
import { useKeys, useOS } from '../os/os'
import { resolve } from '../os/keys'
import { Tabs, Banner, useKeepVisible } from '../os/ui'
import { usePersistent } from '../os/store'
import { PlotCanvas, drawAxes, mapper, niceStep, type Win } from '../os/plot'
import { normPdf } from '../math/special'
import { useDataTable, weighted, summary, type Summary } from './data'
import { COLORS, fmt, evalNumber } from './shared'

const NAMES = ['V1', 'N1', 'V2', 'N2', 'V3', 'N3']
const SERIES_COLORS = [COLORS[0], COLORS[1], COLORS[2]]
type GType = 'hist' | 'box' | 'cumul' | 'normal'

const ROWS: [string, (s: Summary) => number | string][] = [
  ['Effectif total', (s) => s.N], ['Minimum', (s) => s.min], ['Maximum', (s) => s.max], ['Étendue', (s) => s.range],
  ['Moyenne x̄', (s) => s.mean], ['Écart type σ', (s) => s.sd], ['Variance V', (s) => s.v], ['Écart type s', (s) => s.s],
  ['Premier quartile Q1', (s) => s.q1], ['Médiane Me', (s) => s.med], ['Troisième quartile Q3', (s) => s.q3],
  ['Écart interquartile', (s) => s.iqr], ['Mode', (s) => s.mode.slice(0, 3).map((m) => fmt(m)).join(' ; ') + (s.mode.length > 3 ? '…' : '')],
  ['Somme Σx', (s) => s.sum], ['Somme des carrés Σx²', (s) => s.sum2],
]

export default function Statistiques() {
  const os = useOS()
  const [tab, setTab] = useState(0)
  const [tabFocus, setTabFocus] = useState(false)
  const table = useDataTable('stats:data', NAMES, [SERIES_COLORS[0], SERIES_COLORS[0], SERIES_COLORS[1], SERIES_COLORS[1], SERIES_COLORS[2], SERIES_COLORS[2]])
  const [gtype, setGtype] = usePersistent<GType>('stats:gtype', 'hist')
  const [hist, setHist] = usePersistent('stats:hist', { auto: true, width: 1, start: 0 })
  const [cur, setCur] = useState({ s: 0, i: 0 })
  const [srow, setSrow] = useState(0)
  const statRef = useKeepVisible(srow)

  const series = useMemo(() => [0, 1, 2].map((k) => weighted(table.data[2 * k], table.data[2 * k + 1])), [table.data])
  const sums = useMemo(() => series.map(summary), [series])
  const active = [0, 1, 2].filter((k) => sums[k])

  // classes de l'histogramme
  const bins = useMemo(() => {
    if (!active.length) return null
    const all = active.flatMap((k) => series[k])
    const min = Math.min(...all.map((p) => p.x)), max = Math.max(...all.map((p) => p.x))
    let width = hist.width, start = hist.start
    if (hist.auto) {
      const range = max - min
      width = range === 0 ? 1 : niceStep(range, 10, 1)
      const distinct = new Set(all.map((p) => p.x)).size
      if (distinct <= 12 && all.every((p) => Number.isInteger(p.x))) width = Math.max(1, width)
      start = Math.floor(min / width) * width
    }
    const n = Math.max(1, Math.min(200, Math.floor((max - start) / width) + 1))
    const counts = active.map((k) => {
      const c = new Array(n).fill(0)
      for (const p of series[k]) { const b = Math.floor((p.x - start) / width + 1e-9); if (b >= 0 && b < n) c[b] += p.n }
      return c
    })
    return { start, width, n, counts }
  }, [series, hist, active.length])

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
    if (tab === 1) {
      if (r.action === 'back') { setTabFocus(true); return true }
      if (!active.length) { if (r.action === 'up') setTabFocus(true); return true }
      if (r.action === 'toolbox' || r.action === 'ok' || r.action === 'exe') {
        os.openMenu({ title: 'Type de graphique', items: [
          { label: 'Histogramme', run: () => { setGtype('hist'); setCur({ s: 0, i: 0 }) } },
          { label: 'Boîte à moustaches', run: () => { setGtype('box'); setCur({ s: 0, i: 0 }) } },
          { label: 'Fréquences cumulées', run: () => { setGtype('cumul'); setCur({ s: 0, i: 0 }) } },
          { label: 'Courbe normale ajustée', run: () => { setGtype('normal'); setCur({ s: 0, i: 0 }) } },
          ...(gtype === 'hist' ? [
            { label: 'Réglage des classes', run: () => os.prompt('Largeur des classes', String(bins?.width ?? 1), (w) => os.prompt('Début de la 1re classe', String(bins?.start ?? 0), (s) => {
              try { const W = evalNumber(w), S = evalNumber(s); if (W <= 0) throw 0; setHist({ auto: false, width: W, start: S }) } catch { os.toast('Valeur incorrecte') }
            })) },
            { label: 'Classes automatiques', run: () => setHist({ ...hist, auto: true }) },
          ] : []),
        ] })
        return true
      }
      const si = Math.min(cur.s, active.length - 1)
      const nItems = gtype === 'hist' ? bins!.n : gtype === 'box' ? 5 : series[active[si]].length
      if (r.action === 'left') setCur({ ...cur, i: Math.max(0, cur.i - 1) })
      else if (r.action === 'right') setCur({ ...cur, i: Math.min(nItems - 1, cur.i + 1) })
      else if (r.action === 'up') { if (si === 0) setTabFocus(true); else setCur({ s: si - 1, i: 0 }) }
      else if (r.action === 'down') setCur({ s: Math.min(active.length - 1, si + 1), i: 0 })
      return true
    }
    if (r.action === 'up') { if (srow === 0) setTabFocus(true); else setSrow(srow - 1); return true }
    if (r.action === 'down') { setSrow(Math.min(ROWS.length - 1, srow + 1)); return true }
    if (r.action === 'back') { setTabFocus(true); return true }
    return true
  })

  const tabs = <Tabs tabs={['Données', 'Graphique', 'Stats']} active={tab} focused={tabFocus} />
  if (tab === 0) return <>{tabs}{table.render(!tabFocus)}</>

  if (!active.length) return <>{tabs}<div className="empty">Aucune donnée.<br />Saisissez des valeurs dans l'onglet Données.</div></>

  if (tab === 2) {
    return (
      <>
        {tabs}
        <div className="scroll" ref={statRef}>
          <div className="stat-grid" style={{ gridTemplateColumns: `1.6fr repeat(${active.length}, 1fr)` }}>
            <div className="th" />
            {active.map((k) => <div key={k} className="th" style={{ color: SERIES_COLORS[k] }}>V{k + 1}/N{k + 1}</div>)}
            {ROWS.map(([label, f], i) => (
              <Line key={label} label={label} sel={i === srow && !tabFocus} vals={active.map((k) => { const v = f(sums[k]!); return typeof v === 'number' ? fmt(v) : v })} />
            ))}
          </div>
        </div>
      </>
    )
  }

  // graphique
  const si = Math.min(cur.s, active.length - 1)
  const k = active[si]
  const S = sums[k]!
  let banner = null
  let draw: (ctx: CanvasRenderingContext2D, w: number, h: number) => void
  if (gtype === 'hist' && bins) {
    const maxC = Math.max(1, ...bins.counts.flat())
    const win: Win = { xmin: bins.start - bins.width * 0.6, xmax: bins.start + bins.width * (bins.n + 0.6), ymin: -maxC * 0.12, ymax: maxC * 1.15 }
    const i = Math.min(cur.i, bins.n - 1)
    const c = bins.counts[si][i]
    banner = <><span><b>[{fmt(bins.start + i * bins.width)} ; {fmt(bins.start + (i + 1) * bins.width)}[</b></span><span><b>Effectif </b>{fmt(c)}</span><span><b>Fréq. </b>{fmt(c / S.N)}</span></>
    draw = (ctx, w, h) => {
      drawAxes(ctx, win, w, h, { xLabelsOnly: true })
      const { X, Y } = mapper(win, w, h)
      active.forEach((kk, j) => {
        const counts = bins.counts[j]
        for (let b = 0; b < bins.n; b++) {
          if (!counts[b]) continue
          const x0 = X(bins.start + b * bins.width), x1 = X(bins.start + (b + 1) * bins.width)
          const sub = (x1 - x0) / active.length
          const color = SERIES_COLORS[kk]
          ctx.fillStyle = color + (j === si && b === i ? 'ff' : '99')
          ctx.fillRect(x0 + sub * j + 0.5, Y(counts[b]), sub - 1, Y(0) - Y(counts[b]))
        }
      })
      ctx.strokeStyle = '#1b232c'; ctx.lineWidth = 1.5
      const x0 = X(bins.start + i * bins.width), x1 = X(bins.start + (i + 1) * bins.width)
      ctx.strokeRect(x0 + 0.5, Y(bins.counts[si][i]) - 0.5, x1 - x0 - 1, Y(0) - Y(bins.counts[si][i]) + 1)
    }
  } else if (gtype === 'box') {
    const all = active.map((kk) => sums[kk]!)
    const lo = Math.min(...all.map((s) => s.min)), hi = Math.max(...all.map((s) => s.max))
    const pad = (hi - lo || 1) * 0.12
    const win: Win = { xmin: lo - pad, xmax: hi + pad, ymin: 0, ymax: 1 }
    const names = ['Minimum', 'Q1', 'Médiane', 'Q3', 'Maximum']
    const vals = [S.min, S.q1, S.med, S.q3, S.max]
    const i = Math.min(cur.i, 4)
    banner = <><span><b>{names[i]} </b>{fmt(vals[i])}</span><span style={{ color: SERIES_COLORS[k] }}>V{k + 1}/N{k + 1}</span></>
    draw = (ctx, w, h) => {
      const { X } = mapper(win, w, h)
      drawAxes(ctx, { ...win, ymin: -0.1, ymax: 1 }, w, h, { xLabelsOnly: true, grid: false })
      const n = active.length, band = (h - 24) / n
      active.forEach((kk, j) => {
        const s = sums[kk]!, cy = 8 + band * j + band / 2, bh = Math.min(30, band * 0.55)
        ctx.strokeStyle = SERIES_COLORS[kk]; ctx.fillStyle = SERIES_COLORS[kk] + '33'; ctx.lineWidth = 1.6
        ctx.beginPath(); ctx.moveTo(X(s.min), cy); ctx.lineTo(X(s.q1), cy); ctx.moveTo(X(s.q3), cy); ctx.lineTo(X(s.max), cy)
        ctx.moveTo(X(s.min), cy - bh / 3); ctx.lineTo(X(s.min), cy + bh / 3); ctx.moveTo(X(s.max), cy - bh / 3); ctx.lineTo(X(s.max), cy + bh / 3); ctx.stroke()
        ctx.fillRect(X(s.q1), cy - bh / 2, X(s.q3) - X(s.q1), bh); ctx.strokeRect(X(s.q1), cy - bh / 2, X(s.q3) - X(s.q1), bh)
        ctx.lineWidth = 2.4; ctx.beginPath(); ctx.moveTo(X(s.med), cy - bh / 2); ctx.lineTo(X(s.med), cy + bh / 2); ctx.stroke()
        if (j === si) {
          ctx.strokeStyle = '#1b232c'; ctx.lineWidth = 1; ctx.setLineDash([2, 2])
          ctx.beginPath(); ctx.moveTo(X(vals[i]) + 0.5, 0); ctx.lineTo(X(vals[i]) + 0.5, h - 14); ctx.stroke(); ctx.setLineDash([])
          ctx.fillStyle = '#1b232c'; ctx.beginPath(); ctx.arc(X(vals[i]), cy, 3, 0, 7); ctx.fill()
        }
      })
    }
  } else if (gtype === 'cumul') {
    const pts = series[k]
    let c = 0
    const cum = pts.map((p) => { c += p.n; return { x: p.x, y: c / S.N } })
    const pad = (S.range || 1) * 0.1
    const win: Win = { xmin: S.min - pad, xmax: S.max + pad, ymin: -0.08, ymax: 1.1 }
    const i = Math.min(cur.i, cum.length - 1)
    banner = <><span><b>x=</b>{fmt(cum[i].x)}</span><span><b>Fréq. cumulée </b>{fmt(cum[i].y)}</span></>
    draw = (ctx, w, h) => {
      drawAxes(ctx, win, w, h)
      const { X, Y } = mapper(win, w, h)
      active.forEach((kk) => {
        let cc = 0; const N = sums[kk]!.N
        ctx.strokeStyle = SERIES_COLORS[kk]; ctx.lineWidth = 1.8; ctx.beginPath()
        ctx.moveTo(0, Y(0))
        for (const p of series[kk]) { ctx.lineTo(X(p.x), Y(cc / N)); cc += p.n; ctx.lineTo(X(p.x), Y(cc / N)) }
        ctx.lineTo(w, Y(1)); ctx.stroke()
      })
      ctx.fillStyle = '#fff'; ctx.strokeStyle = SERIES_COLORS[k]; ctx.lineWidth = 2
      ctx.beginPath(); ctx.arc(X(cum[i].x), Y(cum[i].y), 4, 0, 7); ctx.fill(); ctx.stroke()
    }
  } else {
    const pad = Math.max(S.range * 0.2, 3 * S.sd || 1)
    const win: Win = { xmin: S.mean - pad - S.sd, xmax: S.mean + pad + S.sd, ymin: 0, ymax: 1 }
    const maxD = S.sd > 0 ? normPdf(S.mean, S.mean, S.sd) : 1
    win.ymin = -maxD * 0.1; win.ymax = maxD * 1.2
    banner = <><span><b>μ=</b>{fmt(S.mean)}</span><span><b>σ=</b>{fmt(S.sd)}</span></>
    draw = (ctx, w, h) => {
      drawAxes(ctx, win, w, h, { xLabelsOnly: true })
      const { X, Y } = mapper(win, w, h)
      const W = bins?.width ?? 1
      ctx.fillStyle = SERIES_COLORS[k] + '55'
      if (bins) bins.counts[si].forEach((c, b) => { if (c) { const d = c / S.N / W; ctx.fillRect(X(bins.start + b * W) + 0.5, Y(d), X(bins.start + (b + 1) * W) - X(bins.start + b * W) - 1, Y(0) - Y(d)) } })
      if (S.sd > 0) {
        ctx.strokeStyle = SERIES_COLORS[k]; ctx.lineWidth = 2; ctx.beginPath()
        for (let px = 0; px <= w; px++) { const x = win.xmin + (win.xmax - win.xmin) * px / w; const y = Y(normPdf(x, S.mean, S.sd)); if (px) ctx.lineTo(px, y); else ctx.moveTo(px, y) }
        ctx.stroke()
      }
    }
  }
  return (
    <>
      {tabs}
      <PlotCanvas deps={[gtype, bins, cur, sums, hist]} draw={draw} />
      <Banner>{banner}</Banner>
    </>
  )
}

function Line({ label, vals, sel }: { label: string; vals: string[]; sel: boolean }) {
  return (
    <>
      <div className={'td lab' + (sel ? ' cell-sel' : '')}>{label}</div>
      {vals.map((v, i) => <div key={i} className={'td' + (sel ? ' cell-sel' : '')}>{v}</div>)}
    </>
  )
}
