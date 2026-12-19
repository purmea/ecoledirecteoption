import { useMemo, useState } from 'react'
import { useKeys, useOS, type MenuItem } from '../os/os'
import { resolve } from '../os/keys'
import { Tabs, Row, EditLine, Button, Banner, useKeepVisible } from '../os/ui'
import { applyEdit, edit, insert, type EditState } from '../os/editing'
import { usePersistent, useSettings } from '../os/store'
import { PlotCanvas, drawAxes, drawCurve, drawParam, drawCursor, mapper, autoY, type Win } from '../os/plot'
import { compileReal, derivative, integrate } from '../math/evaluate'
import { MathView } from '../math/render'
import { cachedParse, calcCtx, COLORS, fmt, parseOpts, evalNumber, type FuncDef } from './shared'
import { TOOLBOX } from './Calculs'

const NAMES = ['f', 'g', 'h', 'p', 'q', 'r', 's', 't']
const VAR: Record<string, string> = { f: 'x', polar: 'θ', param: 't' }
type Kind = 'f' | 'polar' | 'param'

interface Fn { def: FuncDef; f: (x: number) => number; g?: (x: number) => number; kind: Kind }

function compile(defs: FuncDef[]): Fn[] {
  const ctx = calcCtx()
  const out: Fn[] = []
  for (const d of defs) {
    if (!d.active || !d.expr) continue
    const kind = (d.kind ?? 'f') as Kind
    const n = cachedParse(d.expr, parseOpts)
    if (!n) continue
    const f = compileReal(n, VAR[kind], ctx)
    let g: ((x: number) => number) | undefined
    if (kind === 'param') { const n2 = cachedParse(d.expr2 ?? '', parseOpts); if (!n2) continue; g = compileReal(n2, 't', ctx) }
    out.push({ def: d, f, g, kind })
  }
  return out
}

const ANG = { rad: 1, deg: Math.PI / 180, grad: Math.PI / 200 }
function xy(fn: Fn, t: number, angle: keyof typeof ANG): [number, number] {
  if (fn.kind === 'f') return [t, fn.f(t)]
  if (fn.kind === 'param') return [fn.f(t), fn.g!(t)]
  const r = fn.f(t), th = t * ANG[angle]
  return [r * Math.cos(th), r * Math.sin(th)]
}

type Calc = null | { kind: 'integral'; a?: number } | { kind: 'tangent' }

export default function Grapheur() {
  const os = useOS()
  const s = useSettings()
  const [defs, setDefs] = usePersistent<FuncDef[]>('graph:funcs', [])
  const [tab, setTab] = useState(0)
  const [tabFocus, setTabFocus] = useState(false)
  const [sel, setSel] = useState(0) // ligne (defs.length = ajouter, +1/+2 = boutons)
  const [col, setCol] = useState<0 | 1>(1)
  const [editing, setEditing] = useState<null | { idx: number; part: 1 | 2; st: EditState }>(null)
  const [win, setWin] = usePersistent<Win & { auto: boolean }>('graph:win', { xmin: -10, xmax: 10, ymin: -5, ymax: 5, auto: true })
  const [cur, setCur] = useState<{ fi: number; t: number }>({ fi: 0, t: 0 })
  const [nav, setNav] = useState(false)
  const [msg, setMsg] = useState<string | null>(null)
  const [calc, setCalc] = useState<Calc>(null)
  const [shade, setShade] = useState<null | { a: number; b: number; fi: number }>(null)
  const [tbl, setTbl] = usePersistent('graph:table', { start: 0, step: 1 })
  const [cell, setCell] = useState({ r: 0, c: 0 })
  const listRef = useKeepVisible(sel)
  const tableRef = useKeepVisible(cell)

  const fns = useMemo(() => compile(defs), [defs, s.angle])
  const tRange: [number, number] = s.angle === 'deg' ? [0, 360] : s.angle === 'grad' ? [0, 400] : [0, 2 * Math.PI]

  // fenêtre effective
  const view: Win = useMemo(() => {
    if (!win.auto) return win
    const cart = fns.filter((f) => f.kind === 'f').map((f) => f.f)
    let [ymin, ymax] = cart.length ? autoY(cart, win.xmin, win.xmax) : [-5, 5]
    for (const fn of fns) if (fn.kind !== 'f') for (let i = 0; i <= 200; i++) {
      const [x, y] = xy(fn, tRange[0] + (tRange[1] - tRange[0]) * i / 200, s.angle)
      if (isFinite(y)) { ymin = Math.min(ymin, y * 1.1); ymax = Math.max(ymax, y * 1.1) }
      void x
    }
    return { xmin: win.xmin, xmax: win.xmax, ymin, ymax }
  }, [win, fns, s.angle])

  const curFn = fns[Math.min(cur.fi, fns.length - 1)]
  const W = 320, H = 222 - 22 - 20

  function update(i: number, p: Partial<FuncDef>) { setDefs(defs.map((d, j) => (j === i ? { ...d, ...p } : d))) }
  function addFunc(kind: Kind) {
    const used = new Set(defs.map((d) => d.name))
    const name = NAMES.find((n) => !used.has(n))
    if (!name) { os.toast('Nombre maximal de fonctions atteint'); return }
    const d: FuncDef = { name, expr: '', active: true, color: COLORS[defs.length % COLORS.length], kind }
    setDefs([...defs, d])
    setSel(defs.length)
    setEditing({ idx: defs.length, part: 1, st: edit() })
  }
  function rowOptions(i: number) {
    const d = defs[i]
    const items: MenuItem[] = [
      { label: d.active ? 'Masquer la courbe' : 'Afficher la courbe', run: () => update(i, { active: !d.active }) },
      { label: 'Changer la couleur', run: () => update(i, { color: COLORS[(COLORS.indexOf(d.color) + 1) % COLORS.length] }) },
      { label: 'Type de courbe', children: [
        { label: 'Fonction  y = f(x)', run: () => update(i, { kind: 'f', expr: '', expr2: undefined }) },
        { label: 'Polaire  r = f(θ)', run: () => update(i, { kind: 'polar', expr: '', expr2: undefined }) },
        { label: 'Paramétrique', run: () => update(i, { kind: 'param', expr: '', expr2: '' }) },
      ] },
      { label: 'Dérivée f′ dans le tableau', run: () => os.toast('Utilisez diff(f(x),x,x) comme expression') },
      { label: 'Supprimer', run: () => { setDefs(defs.filter((_, j) => j !== i)); setSel(Math.max(0, i - 1)) } },
    ]
    os.openMenu({ title: `${d.name}(${VAR[d.kind ?? 'f']})`, items })
  }

  // ---------- calculs sur la courbe ----------
  const step = (view.xmax - view.xmin) / 160
  function findAfter(g: (x: number) => number, from: number, kind: 'zero' | 'max' | 'min'): number | null {
    const end = view.xmax + (view.xmax - view.xmin) * 2
    const h = (view.xmax - view.xmin) / 800
    let x0 = from + h, y0 = g(x0)
    for (let x = x0 + h; x < end; x += h) {
      const y = g(x)
      if (kind === 'zero') {
        if (isFinite(y0) && isFinite(y) && (y0 === 0 || Math.sign(y0) !== Math.sign(y))) {
          let a = x - h, b = x
          if (y0 === 0) return a
          for (let i = 0; i < 80; i++) { const m = (a + b) / 2, ym = g(m); if (Math.sign(ym) === Math.sign(g(a))) a = m; else b = m }
          const r = (a + b) / 2
          if (Math.abs(g(r)) < 1e-6 * Math.max(1, Math.abs(y0) + Math.abs(y))) return Math.abs(r) < 1e-12 ? 0 : r
        }
      } else {
        const ym = g(x + h)
        if (isFinite(y0) && isFinite(y) && isFinite(ym) && (kind === 'max' ? y >= y0 && y > ym : y <= y0 && y < ym)) {
          // section dorée
          let a = x - h, b = x + h
          const gr = (Math.sqrt(5) - 1) / 2
          for (let i = 0; i < 100; i++) {
            const c = b - gr * (b - a), d = a + gr * (b - a)
            if (kind === 'max' ? g(c) > g(d) : g(c) < g(d)) b = d; else a = c
          }
          return (a + b) / 2
        }
      }
      x0 = x; y0 = y
    }
    return null
  }
  function runCalc(kind: string) {
    if (!curFn) return
    setShade(null); setCalc(null)
    const f = curFn.f
    if (curFn.kind !== 'f' && kind !== 'image') { os.toast('Disponible pour les fonctions y = f(x)'); return }
    if (kind === 'image') {
      os.prompt(`Aller à ${VAR[curFn.kind]} =`, '', (v) => {
        try { const x = evalNumber(v); setCur({ ...cur, t: x }); recenter(x); setMsg(null) } catch { os.toast('Valeur incorrecte') }
      })
      return
    }
    if (kind === 'zero' || kind === 'max' || kind === 'min') {
      const r = findAfter(f, cur.t, kind)
      if (r == null) { os.toast(kind === 'zero' ? 'Aucun zéro trouvé' : kind === 'max' ? 'Aucun maximum trouvé' : 'Aucun minimum trouvé'); return }
      setCur({ ...cur, t: r }); recenter(r)
      setMsg(`${kind === 'zero' ? 'Zéro' : kind === 'max' ? 'Maximum' : 'Minimum'}  x=${fmt(r)}  y=${fmt(f(r))}`)
      return
    }
    if (kind === 'inter') {
      const others = fns.filter((o, i) => o.kind === 'f' && i !== cur.fi)
      if (!others.length) { os.toast('Il faut une deuxième fonction'); return }
      let best: number | null = null, bestG: Fn | null = null
      for (const o of others) {
        const r = findAfter((x) => f(x) - o.f(x), cur.t, 'zero')
        if (r != null && (best == null || r < best)) { best = r; bestG = o }
      }
      if (best == null) { os.toast('Aucune intersection trouvée'); return }
      setCur({ ...cur, t: best }); recenter(best)
      setMsg(`Intersection avec ${bestG!.def.name}  x=${fmt(best)}  y=${fmt(f(best))}`)
      return
    }
    if (kind === 'integral') { setCalc({ kind: 'integral' }); setMsg('Borne inférieure : déplacer puis OK'); return }
    if (kind === 'tangent') { setCalc({ kind: 'tangent' }); setMsg(null); return }
    if (kind === 'deriv') { const d = derivative(f, cur.t); setMsg(`f′(${fmt(cur.t)}) = ${fmt(d)}`); return }
  }
  function recenter(x: number) {
    if (x < view.xmin || x > view.xmax) {
      const wd = view.xmax - view.xmin
      setWin({ ...win, xmin: x - wd / 2, xmax: x + wd / 2 })
    }
  }
  function zoom(factor: number) {
    const [cx, cy] = curFn ? xy(curFn, cur.t, s.angle) : [0, 0]
    const ccx = isFinite(cx) ? cx : (view.xmin + view.xmax) / 2, ccy = isFinite(cy) ? cy : (view.ymin + view.ymax) / 2
    setWin({
      xmin: ccx - (ccx - view.xmin) * factor, xmax: ccx + (view.xmax - ccx) * factor,
      ymin: ccy - (ccy - view.ymin) * factor, ymax: ccy + (view.ymax - ccy) * factor, auto: false,
    })
  }
  function windowForm() {
    const ask = (label: string, key: keyof Win, next?: () => void) => os.prompt(label, String(+view[key].toPrecision(6)), (v) => {
      try { const x = evalNumber(v); setWin((w) => ({ ...view, ...w, [key]: x, auto: false })); next?.() } catch { os.toast('Valeur incorrecte') }
    })
    ask('X min', 'xmin', () => ask('X max', 'xmax', () => ask('Y min', 'ymin', () => ask('Y max', 'ymax'))))
  }
  function graphMenu() {
    os.openMenu({ title: 'Graphique', items: [
      { label: 'Calculer', children: [
        { label: 'Image', hint: 'f(a)', run: () => runCalc('image') },
        { label: 'Zéro suivant', run: () => runCalc('zero') },
        { label: 'Maximum suivant', run: () => runCalc('max') },
        { label: 'Minimum suivant', run: () => runCalc('min') },
        { label: 'Intersection', run: () => runCalc('inter') },
        { label: 'Nombre dérivé', run: () => runCalc('deriv') },
        { label: 'Tangente', run: () => runCalc('tangent') },
        { label: 'Intégrale', run: () => runCalc('integral') },
      ] },
      { label: 'Zoom automatique', run: () => { setWin({ xmin: -10, xmax: 10, ymin: -5, ymax: 5, auto: true }); setShade(null) } },
      { label: 'Repère orthonormé', run: () => { const xr = (view.xmax - view.xmin) / 2 * (H / W), cy = (view.ymin + view.ymax) / 2; setWin({ ...view, ymin: cy - xr, ymax: cy + xr, auto: false }) } },
      { label: 'Réglage de la fenêtre', run: windowForm },
      { label: 'Déplacer la fenêtre', hint: 'flèches', run: () => { setNav(true); setMsg('Navigation : flèches, OK pour finir') } },
      { label: 'Zoom avant', hint: '+', run: () => zoom(1 / 1.5) },
      { label: 'Zoom arrière', hint: '−', run: () => zoom(1.5) },
    ] })
  }

  // ---------- touches ----------
  useKeys((ev) => {
    if (editing) {
      const r = resolve(ev, 'math')
      const d = defs[editing.idx]
      if (r.action === 'exe' || r.action === 'ok') {
        const text = editing.st.text.trim()
        if (text && !cachedParse(text, parseOpts)) { os.toast('Erreur de syntaxe'); return true }
        if (editing.part === 1) {
          update(editing.idx, { expr: text })
          if (d.kind === 'param') { setEditing({ idx: editing.idx, part: 2, st: edit(d.expr2 ?? '') }); return true }
        } else update(editing.idx, { expr2: text })
        setEditing(null)
        return true
      }
      if (r.action === 'back') {
        if (!d.expr && editing.part === 1) setDefs(defs.filter((_, j) => j !== editing.idx))
        setEditing(null); return true
      }
      if (r.action === 'xnt') { setEditing({ ...editing, st: insert(editing.st, VAR[d.kind ?? 'f']) }); return true }
      if (r.action === 'toolbox') { os.openMenu({ title: 'Outils', items: TOOLBOX, onInsert: (t) => setEditing((e) => e && { ...e, st: insert(e.st, t) }) }); return true }
      const st = applyEdit(editing.st, r)
      if (st) setEditing({ ...editing, st })
      return true
    }
    const r = resolve(ev, 'nav')
    if (tabFocus) {
      if (r.action === 'left') setTab(Math.max(0, tab - 1))
      else if (r.action === 'right') setTab(Math.min(2, tab + 1))
      else if (r.action === 'down' || r.action === 'ok' || r.action === 'exe') setTabFocus(false)
      else if (r.action === 'back') return false
      return true
    }
    if (tab === 0) {
      const n = defs.length
      if (r.action === 'up') { if (sel === 0) setTabFocus(true); else setSel(sel > n ? n : sel - 1); return true }
      if (r.action === 'down') { setSel(Math.min(n + 1, sel + 1)); return true }
      if (sel > n) {
        if (r.action === 'left' || r.action === 'right') { setSel(r.action === 'left' ? n + 1 : n + 2); return true }
        if (r.action === 'ok' || r.action === 'exe') { setTab(sel === n + 1 ? 1 : 2); return true }
        if (r.action === 'back') { setTabFocus(true); return true }
        return true
      }
      if (sel === n) {
        if (r.action === 'ok' || r.action === 'exe') { addFunc('f'); return true }
        if (r.action === 'toolbox') { os.openMenu({ title: 'Nouvelle courbe', items: [
          { label: 'Fonction  y = f(x)', run: () => addFunc('f') },
          { label: 'Polaire  r = f(θ)', run: () => addFunc('polar') },
          { label: 'Paramétrique', run: () => addFunc('param') },
        ] }); return true }
        if (r.action === 'back') { setTabFocus(true); return true }
        return true
      }
      if (r.action === 'left') { setCol(0); return true }
      if (r.action === 'right') { setCol(1); return true }
      if (r.action === 'ok' || r.action === 'exe') {
        if (col === 0) rowOptions(sel)
        else setEditing({ idx: sel, part: 1, st: edit(defs[sel].expr) })
        return true
      }
      if (r.action === 'toolbox') { rowOptions(sel); return true }
      if (r.action === 'backspace') { setDefs(defs.filter((_, j) => j !== sel)); setSel(Math.max(0, sel - 1)); return true }
      if (r.action === 'back') { setTabFocus(true); return true }
      if (r.action === 'text' || r.action === 'xnt') {
        const st = r.action === 'xnt' ? edit(VAR[defs[sel].kind ?? 'f']) : applyEdit(edit(), resolve(ev, 'math'))!
        setEditing({ idx: sel, part: 1, st })
        return true
      }
      return true
    }
    if (tab === 1) {
      if (!fns.length) { if (r.action === 'back' || r.action === 'up') { setTabFocus(true); return true } return true }
      const m = resolve(ev, 'math')
      if (nav) {
        const dx = (view.xmax - view.xmin) / 10, dy = (view.ymax - view.ymin) / 10
        const mv = (a: number, b: number) => setWin({ xmin: view.xmin + a, xmax: view.xmax + a, ymin: view.ymin + b, ymax: view.ymax + b, auto: false })
        if (r.action === 'left') mv(-dx, 0)
        else if (r.action === 'right') mv(dx, 0)
        else if (r.action === 'up') mv(0, dy)
        else if (r.action === 'down') mv(0, -dy)
        else if (m.text === '+') zoom(1 / 1.5)
        else if (m.text === '-') zoom(1.5)
        else if (r.action === 'ok' || r.action === 'back' || r.action === 'exe') { setNav(false); setMsg(null) }
        return true
      }
      const fn = curFn
      const tStep = fn.kind === 'f' ? step : (tRange[1] - tRange[0]) / 200
      if (r.action === 'left' || r.action === 'right') {
        const t = cur.t + (r.action === 'left' ? -tStep : tStep)
        setCur({ ...cur, t })
        if (fn.kind === 'f') {
          const wd = view.xmax - view.xmin
          if (t < view.xmin) setWin({ ...win, ...(win.auto ? {} : view), xmin: view.xmin - wd / 4, xmax: view.xmax - wd / 4 })
          if (t > view.xmax) setWin({ ...win, ...(win.auto ? {} : view), xmin: view.xmin + wd / 4, xmax: view.xmax + wd / 4 })
        }
        if (!calc) setMsg(null)
        return true
      }
      if (r.action === 'up' || r.action === 'down') {
        if (fns.length > 1) {
          const fi = (cur.fi + (r.action === 'up' ? -1 : 1) + fns.length) % fns.length
          const t = fns[fi].kind === fn.kind ? cur.t : fns[fi].kind === 'f' ? 0 : tRange[0]
          setCur({ fi, t }); setMsg(null)
        }
        return true
      }
      if (m.text === '+') { zoom(1 / 1.5); return true }
      if (m.text === '-') { zoom(1.5); return true }
      if (r.action === 'ok' || r.action === 'exe') {
        if (calc?.kind === 'integral') {
          if (calc.a == null) { setCalc({ kind: 'integral', a: cur.t }); setMsg('Borne supérieure : déplacer puis OK'); return true }
          const a = Math.min(calc.a, cur.t), b = Math.max(calc.a, cur.t)
          const v = integrate(fn.f, a, b)
          setShade({ a, b, fi: cur.fi }); setCalc(null)
          setMsg(`∫ de ${fmt(a)} à ${fmt(b)} = ${fmt(v)}`)
          return true
        }
        graphMenu(); return true
      }
      if (r.action === 'toolbox') { graphMenu(); return true }
      if (r.action === 'back') {
        if (calc || shade || msg) { setCalc(null); setShade(null); setMsg(null); return true }
        setTabFocus(true); return true
      }
      return true
    }
    // tableau
    const ncol = 1 + fns.filter((f) => f.kind === 'f').length
    if (r.action === 'up') { if (cell.r === 0) setTabFocus(true); else setCell({ ...cell, r: cell.r - 1 }); return true }
    if (r.action === 'down') { setCell({ ...cell, r: Math.min(99, cell.r + 1) }); return true }
    if (r.action === 'left') { setCell({ ...cell, c: Math.max(0, cell.c - 1) }); return true }
    if (r.action === 'right') { setCell({ ...cell, c: Math.min(ncol - 1, cell.c + 1) }); return true }
    if (r.action === 'ok' || r.action === 'exe' || r.action === 'toolbox') {
      os.openMenu({ title: 'Tableau', items: [
        { label: 'Régler l\'intervalle', run: () => os.prompt('Valeur de départ', String(tbl.start), (v) => {
          try { const a = evalNumber(v); os.prompt('Pas', String(tbl.step), (w) => { try { const st = evalNumber(w); if (st <= 0) throw 0; setTbl({ start: a, step: st }) } catch { os.toast('Pas incorrect') } }) } catch { os.toast('Valeur incorrecte') }
        }) },
        { label: 'Commencer à cette valeur', run: () => setTbl({ ...tbl, start: tbl.start + cell.r * tbl.step }) },
      ] })
      return true
    }
    if (r.action === 'back') { setTabFocus(true); return true }
    return true
  })

  // ---------- rendu ----------
  const tabs = <Tabs tabs={['Expressions', 'Graphique', 'Tableau']} active={tab} focused={tabFocus} />

  if (tab === 0) {
    const n = defs.length
    return (
      <>
        {tabs}
        <div className="scroll" ref={listRef}>
          <div className="list">
            {defs.map((d, i) => {
              const v = VAR[d.kind ?? 'f']
              const node = d.expr ? cachedParse(d.expr, parseOpts) : null
              const node2 = d.kind === 'param' && d.expr2 ? cachedParse(d.expr2, parseOpts) : null
              const isSel = i === sel && !tabFocus
              const label = d.kind === 'polar' ? `r${d.name.toUpperCase() === d.name ? '' : ''}(θ)=` : d.kind === 'param' ? `${d.name}:` : `${d.name}(x)=`
              return (
                <Row key={d.name} selected={isSel} style={{ minHeight: d.kind === 'param' ? 40 : 30, opacity: d.active ? 1 : 0.5 }}>
                  <span style={{ width: 9, height: 9, borderRadius: 3, background: d.color, flex: 'none', outline: isSel && col === 0 ? '2px solid #b78a00' : 'none', outlineOffset: 2 }} />
                  <span style={{ fontFamily: 'var(--mono)', color: d.color, fontWeight: 600 }}>{label}</span>
                  {editing?.idx === i ? (
                    <span style={{ flex: 1, minWidth: 0, display: 'flex', flexDirection: 'column' }}>
                      {d.kind === 'param' && editing.part === 2 && <span className="m" style={{ fontSize: 11 }}>x(t)={d.expr}</span>}
                      <EditLine state={editing.st} className="field" prefix={d.kind === 'param' ? <span style={{ color: '#6a7684' }}>{editing.part === 1 ? 'x(t)=' : 'y(t)='}</span> : undefined} />
                    </span>
                  ) : d.kind === 'param' ? (
                    <span style={{ display: 'flex', flexDirection: 'column', gap: 2 }}>
                      <span className="m" style={{ fontSize: 12 }}>x(t)= {node ? <MathView node={node} linear={s.writing === 'linear'} /> : ''}</span>
                      <span className="m" style={{ fontSize: 12 }}>y(t)= {node2 ? <MathView node={node2} linear={s.writing === 'linear'} /> : ''}</span>
                    </span>
                  ) : node ? <MathView node={node} linear={s.writing === 'linear'} /> : <span style={{ color: '#a7b1bb' }}>{d.expr || '…'}</span>}
                  {v === 'x' ? null : null}
                </Row>
              )
            })}
            <Row selected={sel === n && !tabFocus} className="add">+ Ajouter une fonction</Row>
          </div>
          <div className="note" style={{ paddingTop: 2 }}>OK : modifier · ← puis OK : options · outils : type de courbe</div>
        </div>
        <div className="btnbar">
          <Button selected={sel === n + 1 && !tabFocus}>Voir le graphique</Button>
          <Button selected={sel === n + 2 && !tabFocus}>Voir le tableau</Button>
        </div>
      </>
    )
  }

  if (tab === 1) {
    const fn = curFn
    let banner = null
    if (fn) {
      const [x, y] = xy(fn, cur.t, s.angle)
      banner = msg ? <span>{msg}</span> : (
        <>
          {fn.kind !== 'f' && <span><b>{fn.kind === 'polar' ? 'θ' : 't'}=</b>{fmt(cur.t)}</span>}
          <span><b>x=</b>{fmt(x)}</span>
          <span><b style={{ color: fn.def.color }}>{fn.kind === 'f' ? `${fn.def.name}(x)` : 'y'}=</b>{fmt(y)}</span>
          {calc?.kind === 'tangent' && fn.kind === 'f' && (() => { const a = derivative(fn.f, cur.t); return <span><b>y=</b>{fmt(a)}x{(y - a * cur.t) < 0 ? '−' : '+'}{fmt(Math.abs(y - a * cur.t))}</span> })()}
        </>
      )
    }
    return (
      <>
        {tabs}
        {fns.length ? (
          <PlotCanvas deps={[view, fns, cur, shade, calc, s.angle]} draw={(ctx, w, h) => {
            drawAxes(ctx, view, w, h)
            const { X, Y } = mapper(view, w, h)
            if (shade) {
              const f = fns[shade.fi]?.f
              if (f) {
                ctx.fillStyle = (fns[shade.fi].def.color) + '44'
                ctx.beginPath(); ctx.moveTo(X(shade.a), Y(0))
                for (let i = 0; i <= 200; i++) { const x = shade.a + (shade.b - shade.a) * i / 200; const y = f(x); ctx.lineTo(X(x), Y(isFinite(y) ? y : 0)) }
                ctx.lineTo(X(shade.b), Y(0)); ctx.closePath(); ctx.fill()
              }
            }
            if (calc?.kind === 'integral' && calc.a != null) {
              ctx.strokeStyle = '#e8604c'; ctx.setLineDash([3, 3]); ctx.beginPath(); ctx.moveTo(X(calc.a), 0); ctx.lineTo(X(calc.a), h); ctx.stroke(); ctx.setLineDash([])
            }
            for (const f of fns) {
              if (f.kind === 'f') drawCurve(ctx, f.f, view, w, h, f.def.color)
              else drawParam(ctx, (t) => xy(f, t, s.angle)[0], (t) => xy(f, t, s.angle)[1], tRange[0], tRange[1], view, w, h, f.def.color)
            }
            if (calc?.kind === 'tangent' && curFn?.kind === 'f') {
              const a = derivative(curFn.f, cur.t), y0 = curFn.f(cur.t)
              drawCurve(ctx, (x) => y0 + a * (x - cur.t), view, w, h, '#1b232c', 1)
            }
            if (curFn) {
              const [x, y] = xy(curFn, cur.t, s.angle)
              if (isFinite(x) && isFinite(y)) drawCursor(ctx, X(x), Math.max(-10, Math.min(h + 10, Y(y))), curFn.def.color)
            }
          }} />
        ) : <div className="empty">Aucune fonction à tracer.<br />Ajoutez une expression dans l'onglet Expressions.</div>}
        {fns.length > 0 && <Banner>{banner}</Banner>}
      </>
    )
  }

  // tableau
  const cart = fns.filter((f) => f.kind === 'f')
  const rows = Array.from({ length: 100 }, (_, i) => tbl.start + i * tbl.step)
  return (
    <>
      {tabs}
      {cart.length ? (
        <div className="scroll" ref={tableRef} style={{ overflowX: 'auto' }}>
          <div className="table" style={{ gridTemplateColumns: `repeat(${cart.length + 1}, minmax(80px, 1fr))` }}>
            <div className="th">x</div>
            {cart.map((f) => <div key={f.def.name} className="th" style={{ color: f.def.color }}>{f.def.name}(x)</div>)}
            {rows.map((x, ri) => (
              <FragmentRow key={ri} cells={[fmt(+x.toPrecision(12)), ...cart.map((f) => fmt(f.f(x)))]} selC={cell.r === ri && !tabFocus ? cell.c : -1} />
            ))}
          </div>
        </div>
      ) : <div className="empty">Aucune fonction.<br />Ajoutez une expression dans l'onglet Expressions.</div>}
    </>
  )
}

function FragmentRow({ cells, selC }: { cells: string[]; selC: number }) {
  return <>{cells.map((c, i) => <div key={i} className={'td' + (i === selC ? ' cell-sel' : '') + (i === 0 ? ' dim' : '')} style={i === 0 ? { color: '#3f4a57', background: '#fafbfc' } : undefined}>{c}</div>)}</>
}
