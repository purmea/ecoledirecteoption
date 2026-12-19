import { useState } from 'react'
import { useKeys, useOS } from '../os/os'
import { resolve } from '../os/keys'
import { Row, Banner, useKeepVisible } from '../os/ui'
import { usePersistent } from '../os/store'
import { ELEMENTS, FAMILY_COLOR, FAMILY_NAME, configuration, shells, type Element } from './elementsData'

type ColorBy = 'fam' | 'block' | 'en' | 'state'
const BLOCK_COLOR = { s: '#ffc4b3', p: '#c9def8', d: '#f6e9b5', f: '#ddd2f8' }
const STATE_COLOR = { Solide: '#f6e9b5', Liquide: '#bfe7dc', Gaz: '#c9def8', Inconnu: '#e4e8ec' }

function enColor(en: number | null): [string, string] {
  if (en == null) return ['#e4e8ec', '#1b232c']
  const t = Math.max(0, Math.min(1, (en - 0.7) / 3.3))
  const a = [236, 246, 244], b = [10, 101, 93]
  const c = a.map((x, i) => Math.round(x + (b[i] - x) * t))
  return [`rgb(${c.join(',')})`, t > 0.55 ? '#fff' : '#1b232c']
}
function colorOf(e: Element, by: ColorBy): [string, string] {
  if (by === 'en') return enColor(e.en)
  if (by === 'block') return [BLOCK_COLOR[e.block], '#1b232c']
  if (by === 'state') return [STATE_COLOR[e.state], '#1b232c']
  return [FAMILY_COLOR[e.fam], '#1b232c']
}
const norm = (s: string) => s.normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLowerCase()

const CW = 17, CH = 17.5, GX = 0.7, GY = 1.6, X0 = 1.5, Y0 = 3
const px = (col: number) => X0 + col * (CW + GX)
const py = (row: number) => Y0 + (row >= 8 ? row - 0.55 : row) * (CH + GY)

export default function Elements() {
  const os = useOS()
  const [z, setZ] = usePersistent('el:z', 26)
  const [by, setBy] = usePersistent<ColorBy>('el:color', 'fam')
  const [detail, setDetail] = useState(false)
  const [dsel, setDsel] = useState(0)
  const ref = useKeepVisible(dsel)
  const e = ELEMENTS[z - 1]

  function move(dr: number, dc: number) {
    if (dc) {
      let c = e.col + dc
      while (c >= 0 && c < 18) { const f = ELEMENTS.find((x) => x.row === e.row && x.col === c); if (f) { setZ(f.z); return } c += dc }
      return
    }
    const rows = [0, 1, 2, 3, 4, 5, 6, 8, 9]
    let ri = rows.indexOf(e.row) + dr
    while (ri >= 0 && ri < rows.length) {
      const inRow = ELEMENTS.filter((x) => x.row === rows[ri])
      if (inRow.length) {
        const best = inRow.reduce((a, b) => (Math.abs(b.col - e.col) < Math.abs(a.col - e.col) ? b : a))
        setZ(best.z); return
      }
      ri += dr
    }
  }
  function search(initial: string) {
    os.prompt('Rechercher (nom, symbole ou numéro)', initial, (q) => {
      const t = q.trim()
      if (!t) return
      const n = Number(t)
      let f: Element | undefined
      if (Number.isInteger(n) && n >= 1 && n <= 118) f = ELEMENTS[n - 1]
      else f = ELEMENTS.find((x) => x.sym.toLowerCase() === t.toLowerCase()) ?? ELEMENTS.find((x) => norm(x.name).startsWith(norm(t))) ?? ELEMENTS.find((x) => norm(x.name).includes(norm(t)))
      if (f) setZ(f.z); else os.toast('Aucun élément trouvé')
    })
  }
  function menu() {
    os.openMenu({ title: 'Éléments', items: [
      { label: 'Rechercher un élément', run: () => search('') },
      { label: 'Colorer selon', children: ([['fam', 'La famille'], ['block', 'Le bloc'], ['en', "L'électronégativité"], ['state', "L'état à 25 °C"]] as [ColorBy, string][]).map(([k, l]) => ({ label: l, hint: by === k ? '✓' : '', run: () => setBy(k) })) },
    ] })
  }

  const props: [string, string][] = [
    ['Numéro atomique Z', String(e.z)],
    ['Symbole', e.sym],
    ['Masse molaire', e.mass.startsWith('[') ? `${e.mass} g/mol` : `${e.mass.replace('.', ',')} g/mol`],
    ['Famille', FAMILY_NAME[e.fam]],
    ['Période', String(e.period)],
    ['Groupe', e.group ? String(e.group) : e.fam === 'lan' ? 'Lanthanides' : 'Actinides'],
    ['Bloc', e.block],
    ['Configuration', configuration(e.z)],
    ['Configuration complète', configuration(e.z, false)],
    ['Électrons par couche', shells(e.z).join(' · ')],
    ['Électronégativité', e.en == null ? 'Non définie' : String(e.en).replace('.', ',')],
    ['État à 25 °C', e.state],
    ['Nombre de neutrons*', String(Math.round(e.massNum) - e.z)],
  ]

  useKeys((ev) => {
    const r = resolve(ev, 'nav')
    if (detail) {
      if (r.action === 'back') { setDetail(false); return true }
      if (r.action === 'up') setDsel(Math.max(0, dsel - 1))
      else if (r.action === 'down') setDsel(Math.min(props.length - 1, dsel + 1))
      else if (r.action === 'left') setZ(Math.max(1, z - 1))
      else if (r.action === 'right') setZ(Math.min(118, z + 1))
      return true
    }
    if (r.action === 'left') move(0, -1)
    else if (r.action === 'right') move(0, 1)
    else if (r.action === 'up') move(-1, 0)
    else if (r.action === 'down') move(1, 0)
    else if (r.action === 'ok' || r.action === 'exe') { setDetail(true); setDsel(0) }
    else if (r.action === 'toolbox') menu()
    else if (r.action === 'text' && r.text && /^[\p{L}\d]$/u.test(r.text)) search(r.text)
    else return false
    return true
  })

  if (detail) {
    const [bg, fg] = colorOf(e, by)
    return (
      <div className="scroll" ref={ref}>
        <div className="el-head">
          <div className="el-box" style={{ background: bg, color: fg }}>
            <span className="el-z">{e.z}</span><span className="el-s">{e.sym}</span><span className="el-m">{e.mass}</span>
          </div>
          <div><div className="el-name">{e.name}</div><div className="el-fam">{FAMILY_NAME[e.fam]} · ← → élément voisin</div></div>
        </div>
        <div className="list" style={{ paddingTop: 0 }}>
          {props.map(([a, b], i) => <Row key={a} selected={i === dsel} value={<span style={{ fontFamily: 'var(--mono)', color: '#1b232c', fontSize: 11 }}>{b}</span>}>{a}</Row>)}
        </div>
        <div className="note">* pour l'isotope le plus courant (estimation à partir de la masse molaire).</div>
      </div>
    )
  }

  const [bg, fg] = colorOf(e, by)
  const legend = by === 'fam' ? FAMILY_NAME[e.fam] : by === 'block' ? `Bloc ${e.block}` : by === 'en' ? (e.en == null ? 'Électronégativité non définie' : `χ = ${String(e.en).replace('.', ',')} (Pauling)`) : `${e.state} à 25 °C`
  return (
    <>
      <div className="ptable">
        {ELEMENTS.map((x) => {
          const [b, f] = colorOf(x, by)
          return (
            <div key={x.z} className={'pcell' + (x.z === z ? ' sel' : '')} style={{ left: px(x.col), top: py(x.row), width: CW, height: CH, background: b, color: f }}>{x.sym}</div>
          )
        })}
        {[[5, '57-71'], [6, '89-103']].map(([row, t]) => (
          <div key={row} className="pcell ph" style={{ left: px(2), top: py(row as number), width: CW, height: CH }}>{t === '57-71' ? '*' : '**'}</div>
        ))}
        <div className="pcell ph" style={{ left: px(1) + 4, top: py(8), width: CW - 4, height: CH }}>*</div>
        <div className="pcell ph" style={{ left: px(1) + 4, top: py(9), width: CW - 4, height: CH }}>**</div>
        <div className="pbig" style={{ left: px(2) + 4, top: py(0) }}>
          <div className="pbig-box" style={{ background: bg, color: fg }}>
            <span className="pbig-z">{e.z}</span>
            <span className="pbig-s">{e.sym}</span>
            <span className="pbig-m">{e.mass}</span>
          </div>
          <div style={{ minWidth: 0 }}>
            <div className="pbig-name">{e.name}</div>
            <div className="pbig-fam">{configuration(e.z)}</div>
            <div className="pbig-fam">Période {e.period}{e.group ? ` · groupe ${e.group}` : ''}</div>
          </div>
        </div>
      </div>
      <Banner><span style={{ width: 9, height: 9, borderRadius: 2, background: bg, display: 'inline-block', border: '1px solid #0002' }} /><span style={{ fontFamily: 'var(--sans)' }}>{legend}</span><span style={{ marginLeft: 'auto', color: '#6a7684', fontFamily: 'var(--sans)' }}>OK : détails</span></Banner>
    </>
  )
}
