// Tableau de données éditable (Statistiques, Régressions).
import { useState } from 'react'
import { resolve, type KeyEvent } from '../os/keys'
import { useOS } from '../os/os'
import { EditLine, useKeepVisible } from '../os/ui'
import { applyEdit, edit, type EditState } from '../os/editing'
import { usePersistent } from '../os/store'
import { evalNumber, fmt } from './shared'

export type Cols = (number | null)[][]

export function useDataTable(key: string, names: string[], colors: string[]) {
  const os = useOS()
  const [data, setData] = usePersistent<Cols>(key, () => names.map(() => []))
  const [cur, setCur] = useState({ r: 0, c: 0 })
  const [ed, setEd] = useState<EditState | null>(null)
  const ref = useKeepVisible(cur)
  const nrows = Math.max(...data.map((c) => c.length)) + 1

  function setCell(c: number, r: number, v: number | null) {
    setData((d) => {
      const nd = d.map((col) => col.slice())
      const col = nd[c]
      while (col.length <= r) col.push(null)
      col[r] = v
      while (col.length && col[col.length - 1] == null) col.pop()
      return nd
    })
  }
  function commit(): boolean {
    if (!ed) return true
    const t = ed.text.trim()
    if (!t) { setEd(null); return true }
    try {
      const v = evalNumber(t)
      if (!isFinite(v)) throw new Error()
      setCell(cur.c, cur.r, v)
      setEd(null)
      return true
    } catch { os.toast('Valeur incorrecte'); return false }
  }

  // renvoie true si la touche a été traitée ; 'top' si on sort par le haut
  function handle(ev: KeyEvent): boolean | 'top' {
    if (ed) {
      const r = resolve(ev, 'math')
      if (r.action === 'exe' || r.action === 'ok') { if (commit()) setCur({ ...cur, r: cur.r + 1 }); return true }
      if (r.action === 'down') { if (commit()) setCur({ ...cur, r: cur.r + 1 }); return true }
      if (r.action === 'up') { if (commit()) setCur({ ...cur, r: Math.max(0, cur.r - 1) }); return true }
      if (r.action === 'back') { setEd(null); return true }
      const n = applyEdit(ed, r)
      if (n) setEd(n)
      return true
    }
    const r = resolve(ev, 'nav')
    switch (r.action) {
      case 'up': if (cur.r === 0) return 'top'; setCur({ ...cur, r: cur.r - 1 }); return true
      case 'down': setCur({ ...cur, r: Math.min(nrows - 1, cur.r + 1) }); return true
      case 'left': setCur({ ...cur, c: Math.max(0, cur.c - 1) }); return true
      case 'right': setCur({ ...cur, c: Math.min(names.length - 1, cur.c + 1) }); return true
      case 'pageUp': setCur({ ...cur, r: 0 }); return true
      case 'pageDown': setCur({ ...cur, r: nrows - 1 }); return true
      case 'ok': case 'exe': {
        const v = data[cur.c][cur.r]
        setEd(edit(v != null ? String(+v.toPrecision(12)) : ''))
        return true
      }
      case 'backspace': {
        // supprime la valeur et remonte la colonne
        setData((d) => d.map((col, i) => (i === cur.c ? col.filter((_, j) => j !== cur.r) : col)))
        return true
      }
      case 'clear': case 'toolbox': {
        os.openMenu({ title: names[cur.c], items: [
          { label: `Effacer la colonne ${names[cur.c]}`, run: () => setData((d) => d.map((col, i) => (i === cur.c ? [] : col))) },
          { label: 'Trier par ordre croissant', run: () => setData((d) => d.map((col, i) => (i === cur.c ? (col.filter((x) => x != null) as number[]).sort((a, b) => a - b) : col))) },
          { label: 'Remplir : suite arithmétique', run: () => os.prompt('Premier terme', '0', (a) => os.prompt('Pas', '1', (p) => os.prompt('Nombre de valeurs', '10', (n) => {
            try {
              const A = evalNumber(a), P = evalNumber(p), N = Math.round(evalNumber(n))
              if (N < 1 || N > 500) throw 0
              setData((d) => d.map((col, i) => (i === cur.c ? Array.from({ length: N }, (_, k) => +(A + k * P).toPrecision(12)) : col)))
            } catch { os.toast('Valeur incorrecte') }
          }))) },
          { label: 'Tout effacer', run: () => os.confirm('Effacer toutes les colonnes ?', () => setData(names.map(() => []))) },
        ] })
        return true
      }
      case 'text': {
        const n = applyEdit(edit(), resolve(ev, 'math'))
        if (n) setEd(n)
        return true
      }
    }
    return false
  }

  function render(focused: boolean) {
    return (
      <div className="scroll" ref={ref} style={{ overflowX: 'auto' }}>
        <div className="table" style={{ gridTemplateColumns: `repeat(${names.length}, minmax(${names.length > 4 ? 56 : 76}px, 1fr))` }}>
          {names.map((n, i) => <div key={n} className={'th' + (focused && cur.c === i ? ' cell-sel' : '')} style={{ color: colors[i] }}>{n}</div>)}
          {Array.from({ length: Math.max(nrows, 9) }, (_, r) => names.map((_, c) => {
            const v = data[c][r]
            const isSel = focused && cur.r === r && cur.c === c
            return (
              <div key={r + '-' + c} className={'td' + (isSel ? ' cell-sel' : '')} style={{ background: c % 2 ? '#fafbfc' : undefined, borderRight: c % 2 ? '1px solid #dde3e9' : undefined, padding: isSel && ed ? 0 : undefined }}>
                {isSel && ed ? <EditLine state={ed} className="cell-edit" /> : v != null ? fmt(v) : ''}
              </div>
            )
          }))}
        </div>
      </div>
    )
  }
  return { data, setData, cur, editing: !!ed, handle, render }
}

// séries (valeurs, effectifs) -> liste pondérée triée
export function weighted(vals: (number | null)[], freqs?: (number | null)[]) {
  const pts: { x: number; n: number }[] = []
  for (let i = 0; i < vals.length; i++) {
    const x = vals[i]
    if (x == null) continue
    const n = freqs ? freqs[i] ?? (freqs.some((f) => f != null) ? 0 : 1) : 1
    if (n == null || n < 0) continue
    if (n > 0) pts.push({ x, n })
  }
  pts.sort((a, b) => a.x - b.x)
  return pts
}

export interface Summary {
  N: number; min: number; max: number; range: number; mean: number; sd: number; v: number; s: number
  q1: number; med: number; q3: number; iqr: number; sum: number; sum2: number; mode: number[]
}
export function summary(pts: { x: number; n: number }[]): Summary | null {
  const N = pts.reduce((s, p) => s + p.n, 0)
  if (!pts.length || N <= 0) return null
  const sum = pts.reduce((s, p) => s + p.x * p.n, 0)
  const sum2 = pts.reduce((s, p) => s + p.x * p.x * p.n, 0)
  const mean = sum / N
  const v = Math.max(0, pts.reduce((s, p) => s + p.n * (p.x - mean) ** 2, 0) / N)
  const quant = (q: number) => { let c = 0; for (const p of pts) { c += p.n; if (c >= q * N - 1e-9) return p.x } return pts[pts.length - 1].x }
  // médiane : moyenne des deux valeurs centrales si besoin
  let med: number
  { let c = 0; med = pts[pts.length - 1].x
    for (let i = 0; i < pts.length; i++) {
      c += pts[i].n
      if (Math.abs(c - N / 2) < 1e-9 && i + 1 < pts.length) { med = (pts[i].x + pts[i + 1].x) / 2; break }
      if (c > N / 2) { med = pts[i].x; break }
    } }
  const maxN = Math.max(...pts.map((p) => p.n))
  const q1 = quant(0.25), q3 = quant(0.75)
  return {
    N, min: pts[0].x, max: pts[pts.length - 1].x, range: pts[pts.length - 1].x - pts[0].x, mean, v, sd: Math.sqrt(v),
    s: N > 1 ? Math.sqrt(v * N / (N - 1)) : NaN, q1, med, q3, iqr: q3 - q1, sum, sum2, mode: pts.filter((p) => p.n === maxN).map((p) => p.x),
  }
}
