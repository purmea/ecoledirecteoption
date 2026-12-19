import { useMemo, useState, type ReactNode } from 'react'
import { useKeys, useOS, type MenuItem } from '../os/os'
import { resolve } from '../os/keys'
import { Tabs, Row, EditLine, Button, Banner, useKeepVisible } from '../os/ui'
import { applyEdit, edit, insert, type EditState } from '../os/editing'
import { usePersistent, useSettings } from '../os/store'
import { PlotCanvas, drawAxes, drawCursor, drawDot, mapper, type Win } from '../os/plot'
import { MathView } from '../math/render'
import { parse } from '../math/parser'
import { COLORS, evalNumber, fmt, seqValue, type SeqDef } from './shared'
import { TOOLBOX } from './Calculs'

const NAMES: SeqDef['name'][] = ['u', 'v', 'w']
const SEQ_COLORS: Record<string, string> = { u: COLORS[0], v: COLORS[1], w: COLORS[2] }
const SUB = (n: number | string) => String(n).split('').map((c) => '₀₁₂₃₄₅₆₇₈₉'[+c] ?? c).join('')
const TYPE_LABEL: Record<SeqDef['type'], string> = { explicit: 'Explicite', rec1: 'Récurrente d\'ordre 1', rec2: 'Récurrente d\'ordre 2' }
const seqOpts = { isFunc: (x: string) => /^[uvw]$/.test(x) }

// lignes éditables d'une suite
type Part = 'expr' | 'u0' | 'u1'
function parts(d: SeqDef): Part[] { return d.type === 'explicit' ? ['expr'] : d.type === 'rec1' ? ['expr', 'u0'] : ['expr', 'u0', 'u1'] }
function partLabel(d: SeqDef, p: Part): ReactNode {
  const s = d.start
  if (p === 'u0') return <>{d.name}<sub>{s}</sub></>
  if (p === 'u1') return <>{d.name}<sub>{s + 1}</sub></>
  return <>{d.name}<sub>{d.type === 'explicit' ? 'n' : d.type === 'rec1' ? 'n+1' : 'n+2'}</sub></>
}
export default function Suites() {
  const os = useOS()
  const s = useSettings()
  const [defs, _setDefs] = usePersistent<SeqDef[]>('seq:defs', [])
  const setDefs = (d: SeqDef[]) => { try { localStorage.setItem('lyra:seq:defs', JSON.stringify(d)) } catch { /* */ } _setDefs(d) }
  const [tab, setTab] = useState(0)
  const [tabFocus, setTabFocus] = useState(false)
  const [sel, setSel] = useState(0)
  const [editing, setEditing] = useState<null | { name: string; part: Part; st: EditState }>(null)
  const [win, setWin] = usePersistent('seq:win', { nmin: 0, nmax: 20, auto: true, ymin: -5, ymax: 5 })
  const [cur, setCur] = useState({ si: 0, n: 0 })
  const [msg, setMsg] = useState<string | null>(null)
  const [sumSel, setSumSel] = useState<null | { a: number; b?: number }>(null)
  const [tbl, setTbl] = usePersistent('seq:table', { start: 0, step: 1 })
  const [cell, setCell] = useState({ r: 0, c: 0 })
  const listRef = useKeepVisible(sel)
  const tableRef = useKeepVisible(cell)

  // lignes de la liste : (suite, partie)
  const lines: { d: SeqDef; p: Part }[] = defs.flatMap((d) => parts(d).map((p) => ({ d, p })))
  const nl = lines.length
  const active = defs.filter((d) => d.active && d.expr)
  const key = JSON.stringify(defs) + s.angle
  const values = useMemo(() => {
    const out: Record<string, (n: number) => number> = {}
    for (const d of active) out[d.name] = (n: number) => seqValue(d.name, n) ?? NaN
    return out
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [key])

  const curSeq = active[Math.min(cur.si, active.length - 1)]
  const view: Win = useMemo(() => {
    const nmin = win.nmin, nmax = win.nmax
    let ymin = win.ymin, ymax = win.ymax
    if (win.auto) {
      const ys: number[] = []
      for (const d of active) for (let n = Math.max(nmin, d.start); n <= nmax; n++) { const y = values[d.name](n); if (isFinite(y)) ys.push(y) }
      if (ys.length) {
        ymin = Math.min(0, ...ys); ymax = Math.max(0, ...ys)
        if (ymax - ymin < 1e-9) { ymin -= 1; ymax += 1 }
        const pad = (ymax - ymin) * 0.12; ymin -= pad; ymax += pad
      } else { ymin = -5; ymax = 5 }
    }
    const pad = Math.max(0.5, (nmax - nmin) * 0.05)
    return { xmin: nmin - pad, xmax: nmax + pad, ymin, ymax }
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [win, values])

  function update(name: string, p: Partial<SeqDef>) { setDefs(defs.map((d) => (d.name === name ? { ...d, ...p } : d))) }
  function addSeq(type: SeqDef['type']) {
    const used = new Set(defs.map((d) => d.name))
    const name = NAMES.find((n) => !used.has(n))
    if (!name) { os.toast('Trois suites au maximum'); return }
    const d: SeqDef = { name, type, expr: '', u0: '', u1: '', start: 0, active: true }
    const nd = [...defs, d].sort((a, b) => a.name.localeCompare(b.name))
    setDefs(nd)
    const idx = nd.flatMap((x) => parts(x).map((p) => ({ x, p }))).findIndex((l) => l.x.name === name)
    setSel(idx)
    setEditing({ name, part: 'expr', st: edit() })
  }
  function addMenu() {
    if (defs.length >= 3) { os.toast('Trois suites au maximum'); return }
    os.openMenu({ title: 'Nouvelle suite', items: (['explicit', 'rec1', 'rec2'] as const).map((t) => ({
      label: TYPE_LABEL[t], hint: t === 'explicit' ? 'uₙ = f(n)' : t === 'rec1' ? 'uₙ₊₁ = f(uₙ)' : 'uₙ₊₂ = f(uₙ₊₁, uₙ)', run: () => addSeq(t),
    })) })
  }
  function seqOptions(d: SeqDef) {
    const items: MenuItem[] = [
      { label: 'Type de suite', children: (['explicit', 'rec1', 'rec2'] as const).map((t) => ({ label: TYPE_LABEL[t], hint: d.type === t ? '✓' : '', run: () => update(d.name, { type: t, expr: '' }) })) },
      { label: 'Premier rang', hint: `n₀ = ${d.start}`, children: [0, 1].map((k) => ({ label: `Commencer à ${d.name}${SUB(k)}`, hint: d.start === k ? '✓' : '', run: () => update(d.name, { start: k }) })) },
      { label: d.active ? 'Masquer la suite' : 'Afficher la suite', run: () => update(d.name, { active: !d.active }) },
      { label: 'Supprimer la suite', run: () => { setDefs(defs.filter((x) => x.name !== d.name)); setSel(0) } },
    ]
    os.openMenu({ title: `Suite ${d.name}`, items })
  }
  const termsMenu = (): MenuItem[] => [
    { label: 'Termes des suites', children: NAMES.flatMap((n) => [
      { label: `${n}(n)`, insert: `${n}(n)` }, { label: `${n}(n+1)`, insert: `${n}(n+1)` },
    ]) },
    ...TOOLBOX,
  ]
  function windowForm() {
    const ask = (title: string, init: number, f: (v: number) => void, next?: () => void) => os.prompt(title, fmt(init), (v) => { try { f(evalNumber(v)); next?.() } catch { os.toast('Valeur incorrecte') } })
    let nw = { ...win }
    ask('n min', win.nmin, (v) => { nw.nmin = Math.round(v) }, () => ask('n max', win.nmax, (v) => { nw.nmax = Math.round(v) }, () => {
      if (nw.nmax <= nw.nmin) { os.toast('n max doit être > n min'); return }
      nw = { ...nw, auto: true }; setWin(nw)
    }))
  }

  useKeys((ev) => {
    if (editing) {
      const r = resolve(ev, 'math')
      if (r.action === 'exe' || r.action === 'ok') {
        const t = editing.st.text.trim()
        if (t) { try { parse(t, seqOpts) } catch { os.toast('Erreur de syntaxe'); return true } }
        update(editing.name, { [editing.part]: t } as Partial<SeqDef>)
        const d = defs.find((x) => x.name === editing.name)!
        const ps = parts(d), i = ps.indexOf(editing.part)
        if (t && i < ps.length - 1 && !(d as unknown as Record<string, string>)[ps[i + 1]]) { setEditing({ name: d.name, part: ps[i + 1], st: edit() }); setSel(sel + 1) }
        else setEditing(null)
        return true
      }
      if (r.action === 'back') {
        const d = defs.find((x) => x.name === editing.name)
        if (d && editing.part === 'expr' && !d.expr) setDefs(defs.filter((x) => x.name !== d.name))
        setEditing(null); return true
      }
      if (r.action === 'xnt') { setEditing({ ...editing, st: insert(editing.st, 'n') }); return true }
      if (r.action === 'toolbox') { os.openMenu({ title: 'Outils', items: termsMenu(), onInsert: (t) => setEditing((e) => e && { ...e, st: insert(e.st, t) }) }); return true }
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
      if (r.action === 'up') { if (sel === 0) setTabFocus(true); else setSel(sel > nl ? nl : sel - 1); return true }
      if (r.action === 'down') { setSel(Math.min(nl + 1, sel + 1)); return true }
      if (sel > nl) {
        if (r.action === 'left' || r.action === 'right') { setSel(r.action === 'left' ? nl + 1 : nl + 2); return true }
        if (r.action === 'ok' || r.action === 'exe') { setTab(sel === nl + 1 ? 1 : 2); return true }
        if (r.action === 'back') { setTabFocus(true); return true }
        return true
      }
      if (sel === nl) {
        if (r.action === 'ok' || r.action === 'exe' || r.action === 'toolbox') addMenu()
        else if (r.action === 'back') setTabFocus(true)
        return true
      }
      const { d, p } = lines[sel]
      if (r.action === 'ok' || r.action === 'exe') { setEditing({ name: d.name, part: p, st: edit(d[p]) }); return true }
      if (r.action === 'toolbox') { seqOptions(d); return true }
      if (r.action === 'backspace' || r.action === 'clear') { update(d.name, { [p]: '' } as Partial<SeqDef>); return true }
      if (r.action === 'text' && r.text) { setEditing({ name: d.name, part: p, st: insert(edit(), r.text) }); return true }
      if (r.action === 'xnt') { setEditing({ name: d.name, part: p, st: insert(edit(), 'n') }); return true }
      if (r.action === 'back') { setTabFocus(true); return true }
      return true
    }
    if (tab === 1) {
      if (r.action === 'back') {
        if (msg || sumSel) { setMsg(null); setSumSel(null); return true }
        setTabFocus(true); return true
      }
      if (!curSeq) { if (r.action === 'up') setTabFocus(true); return true }
      const n0 = Math.max(curSeq.start, cur.n)
      if (r.action === 'left') { setCur({ ...cur, n: Math.max(curSeq.start, n0 - 1) }); setMsg(null) }
      else if (r.action === 'right') { setCur({ ...cur, n: n0 + 1 }); setMsg(null) }
      else if (r.action === 'up' || r.action === 'down') {
        if (active.length > 1) setCur({ ...cur, si: (cur.si + (r.action === 'up' ? -1 : 1) + active.length) % active.length })
        else if (r.action === 'up') setTabFocus(true)
      } else if (r.action === 'ok' || r.action === 'exe') {
        if (sumSel) {
          if (sumSel.b === undefined) {
            const a = sumSel.a, b = n0
            if (b < a) { os.toast('Le rang final doit être ≥ au rang initial'); return true }
            let sum = 0
            for (let k = a; k <= b; k++) sum += values[curSeq.name](k)
            setSumSel({ a, b }); setMsg(`Σ ${curSeq.name}(k) pour k de ${a} à ${b} = ${fmt(sum, 10)}`)
          } else { setSumSel(null); setMsg(null) }
          return true
        }
        graphMenu()
      } else if (r.action === 'toolbox') graphMenu()
      else if (r.action === 'text' && (r.text === '+' || r.text === '-')) {
        const c = (win.nmin + win.nmax) / 2, h = (win.nmax - win.nmin) / 2 * (r.text === '+' ? 0.66 : 1.5)
        setWin({ ...win, nmin: Math.round(c - h), nmax: Math.max(Math.round(c - h) + 2, Math.round(c + h)) })
      }
      // le curseur reste visible
      if (n0 > win.nmax || n0 < win.nmin) { const w = win.nmax - win.nmin; setWin({ ...win, nmin: n0 > win.nmax ? n0 - w : n0, nmax: n0 > win.nmax ? n0 : n0 + w }) }
      return true
    }
    // tableau
    const cols = 1 + active.length
    if (r.action === 'up') { if (cell.r === 0) setTabFocus(true); else setCell({ ...cell, r: cell.r - 1 }); return true }
    if (r.action === 'down') { setCell({ ...cell, r: Math.min(99, cell.r + 1) }); return true }
    if (r.action === 'left') { setCell({ ...cell, c: Math.max(0, cell.c - 1) }); return true }
    if (r.action === 'right') { setCell({ ...cell, c: Math.min(cols - 1, cell.c + 1) }); return true }
    if (r.action === 'ok' || r.action === 'exe' || r.action === 'toolbox') {
      os.openMenu({ title: 'Tableau', items: [
        { label: 'Régler l\'intervalle', run: () => os.prompt('Rang de départ', String(tbl.start), (v) => {
          try { const a = Math.round(evalNumber(v)); os.prompt('Pas', String(tbl.step), (w) => { try { const st = Math.round(evalNumber(w)); if (st < 1) throw 0; setTbl({ start: a, step: st }) } catch { os.toast('Pas incorrect') } }) } catch { os.toast('Valeur incorrecte') }
        }) },
        { label: 'Commencer à ce rang', run: () => setTbl({ ...tbl, start: tbl.start + cell.r * tbl.step }) },
      ] })
      return true
    }
    if (r.action === 'back') { setTabFocus(true); return true }
    return true
  })

  function graphMenu() {
    os.openMenu({ title: 'Graphique', items: [
      { label: 'Aller au rang n', run: () => os.prompt('n =', String(cur.n), (v) => { try { const n = Math.round(evalNumber(v)); setCur({ ...cur, n: Math.max(curSeq?.start ?? 0, n) }); const w = win.nmax - win.nmin; if (n > win.nmax || n < win.nmin) setWin({ ...win, nmin: n - Math.floor(w / 2), nmax: n + Math.ceil(w / 2) }) } catch { os.toast('Valeur incorrecte') } }) },
      { label: 'Somme des termes', run: () => { setSumSel({ a: Math.max(curSeq?.start ?? 0, cur.n) }); setMsg('Choisir le rang final puis OK') } },
      { label: 'Zoom automatique', run: () => setWin({ ...win, nmin: 0, nmax: 20, auto: true }) },
      { label: 'Réglage de la fenêtre', run: windowForm },
    ] })
  }

  const tabs = <Tabs tabs={['Suites', 'Graphique', 'Tableau']} active={tab} focused={tabFocus} />

  if (tab === 0) {
    return (
      <>
        {tabs}
        <div className="scroll" ref={listRef}>
          <div className="list">
            {lines.map(({ d, p }, i) => {
              const isSel = i === sel && !tabFocus
              const src = d[p]
              let node = null
              try { node = src ? parse(src, seqOpts) : null } catch { node = null }
              const firstOfSeq = p === 'expr'
              return (
                <Row key={d.name + p} selected={isSel} style={{ minHeight: 28, opacity: d.active ? 1 : 0.5, ...(firstOfSeq && i > 0 ? { borderTop: '1px solid #c9d1da' } : {}) }}>
                  <span style={{ width: 9, height: 9, borderRadius: 3, background: firstOfSeq ? SEQ_COLORS[d.name] : 'transparent', flex: 'none' }} />
                  <span className="seq-lab" style={{ color: SEQ_COLORS[d.name] }}>{partLabel(d, p)}=</span>
                  {editing && editing.name === d.name && editing.part === p ? <EditLine state={editing.st} className="field" /> :
                    node ? <MathView node={node} linear={s.writing === 'linear'} /> : <span style={{ color: '#a7b1bb' }}>{src || '…'}</span>}
                  {firstOfSeq && <span className="seq-type">{d.type === 'explicit' ? 'explicite' : d.type === 'rec1' ? 'récurrente' : 'ordre 2'}</span>}
                </Row>
              )
            })}
            <Row selected={sel === nl && !tabFocus} className="add">+ Ajouter une suite</Row>
          </div>
          <div className="note" style={{ paddingTop: 2 }}>OK : modifier · outils : options de la suite · touche x,n,t : insère n</div>
        </div>
        <div className="btnbar">
          <Button selected={sel === nl + 1 && !tabFocus}>Voir le graphique</Button>
          <Button selected={sel === nl + 2 && !tabFocus}>Voir le tableau</Button>
        </div>
      </>
    )
  }

  if (tab === 1) {
    const n0 = curSeq ? Math.max(curSeq.start, cur.n) : 0
    return (
      <>
        {tabs}
        {active.length ? (
          <PlotCanvas deps={[view, values, cur, sumSel, curSeq?.name]} draw={(ctx, w, h) => {
            drawAxes(ctx, view, w, h)
            const { X, Y } = mapper(view, w, h)
            if (sumSel && curSeq) {
              const b = sumSel.b ?? n0
              ctx.fillStyle = SEQ_COLORS[curSeq.name] + '30'
              ctx.fillRect(X(Math.min(sumSel.a, b) - 0.5), 0, X(Math.max(sumSel.a, b) + 0.5) - X(Math.min(sumSel.a, b) - 0.5), h)
            }
            const step = Math.max(1, Math.ceil((win.nmax - win.nmin) / 400))
            for (const d of active) {
              for (let n = Math.max(win.nmin, d.start); n <= win.nmax; n += step) {
                const y = values[d.name](n)
                if (isFinite(y)) drawDot(ctx, X(n), Y(y), SEQ_COLORS[d.name], 2.4)
              }
            }
            if (curSeq) {
              const y = values[curSeq.name](n0)
              if (isFinite(y)) drawCursor(ctx, X(n0), Math.max(-10, Math.min(h + 10, Y(y))), SEQ_COLORS[curSeq.name])
            }
          }} />
        ) : <div className="empty">Aucune suite à représenter.<br />Définissez une suite dans l'onglet Suites.</div>}
        {curSeq && <Banner>{msg ? <span>{msg}</span> : <><span><b>n=</b>{n0}</span><span><b style={{ color: SEQ_COLORS[curSeq.name] }}>{curSeq.name}(n)=</b>{fmt(values[curSeq.name](n0), 10)}</span></>}</Banner>}
      </>
    )
  }

  const rows = Array.from({ length: 100 }, (_, i) => tbl.start + i * tbl.step)
  return (
    <>
      {tabs}
      {active.length ? (
        <div className="scroll" ref={tableRef}>
          <div className="table" style={{ gridTemplateColumns: `repeat(${active.length + 1}, minmax(70px, 1fr))` }}>
            <div className="th">n</div>
            {active.map((d) => <div key={d.name} className="th" style={{ color: SEQ_COLORS[d.name] }}>{d.name}<sub>n</sub></div>)}
            {rows.map((n, ri) => [n, ...active.map((d) => n < d.start ? NaN : values[d.name](n))].map((v, ci) => (
              <div key={ri + '-' + ci} className={'td' + (cell.r === ri && cell.c === ci && !tabFocus ? ' cell-sel' : '')} style={ci === 0 ? { color: '#3f4a57', background: '#fafbfc' } : undefined}>
                {ci === 0 ? n : Number.isNaN(v) ? '' : fmt(v as number)}
              </div>
            )))}
          </div>
        </div>
      ) : <div className="empty">Aucune suite.<br />Définissez une suite dans l'onglet Suites.</div>}
    </>
  )
}
