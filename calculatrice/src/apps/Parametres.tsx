import { useState, type ReactNode } from 'react'
import { useKeys, useOS } from '../os/os'
import { resolve } from '../os/keys'
import { Row, useKeepVisible } from '../os/ui'
import { setSettings, useSettings, resetAll, clearVars, type Settings } from '../os/store'

type Opt<K extends keyof Settings> = { label: string; value: Settings[K] }
interface Choice<K extends keyof Settings = keyof Settings> { kind: 'choice'; key: K; label: string; options: Opt<K>[]; note?: string }
interface Item { kind: 'choice' | 'slider' | 'access' | 'exam' | 'about' | 'reset' | 'digits'; label: string; key?: keyof Settings; options?: Opt<keyof Settings>[]; gap?: boolean }

const ITEMS: Item[] = [
  { kind: 'choice', key: 'angle', label: "Unité d'angle", options: [{ label: 'Radians', value: 'rad' }, { label: 'Degrés', value: 'deg' }, { label: 'Grades', value: 'grad' }] },
  { kind: 'choice', key: 'format', label: 'Format résultat', options: [{ label: 'Décimal', value: 'dec' }, { label: 'Scientifique', value: 'sci' }, { label: 'Ingénieur', value: 'eng' }] },
  { kind: 'digits', key: 'digits', label: 'Chiffres significatifs' },
  { kind: 'choice', key: 'writing', label: 'Format écriture', options: [{ label: 'Naturelle', value: 'natural' }, { label: 'Linéaire', value: 'linear' }] },
  { kind: 'choice', key: 'cplx', label: 'Forme complexe', options: [{ label: 'Réel', value: 'real' }, { label: 'Algébrique a+ib', value: 'alg' }, { label: 'Exponentielle re^iθ', value: 'exp' }] },
  { kind: 'slider', key: 'brightness', label: 'Luminosité', gap: true },
  { kind: 'choice', key: 'sleep', label: 'Mise en veille', options: [{ label: '1 minute', value: 1 }, { label: '2 minutes', value: 2 }, { label: '5 minutes', value: 5 }, { label: '10 minutes', value: 10 }, { label: 'Jamais', value: 0 }] },
  { kind: 'access', label: 'Accessibilité' },
  { kind: 'choice', key: 'pyFont', label: 'Police Python', options: [{ label: 'Grande', value: 'large' }, { label: 'Petite', value: 'small' }] },
  { kind: 'choice', key: 'lang', label: 'Langue', options: [{ label: 'Français', value: 'fr' }] },
  { kind: 'choice', key: 'country', label: 'Pays', options: [{ label: 'France', value: 'FR' }, { label: 'Belgique', value: 'BE' }, { label: 'Suisse', value: 'CH' }, { label: 'Canada', value: 'CA' }, { label: 'Autre pays', value: 'WW' }] },
  { kind: 'exam', label: 'Mode examen' },
  { kind: 'about', label: 'À propos' },
  { kind: 'reset', label: 'Réinitialiser la calculatrice', gap: true },
]

function valueLabel(it: Item, s: Settings): ReactNode {
  if (it.kind === 'choice') return it.options!.find((o) => o.value === s[it.key!])?.label.replace(/ a\+ib| re\^iθ/, '')
  if (it.kind === 'digits') return String(s.digits)
  if (it.kind === 'exam') return s.exam ? 'Actif' : ''
  return null
}

export default function Parametres() {
  const os = useOS()
  const s = useSettings()
  const [sel, setSel] = useState(0)
  const [sub, setSub] = useState<null | { item: Item; sel: number }>(null)
  const ref = useKeepVisible(sel + (sub ? 100 : 0))

  const subRows = (it: Item): { label: string; on?: boolean; toggle?: boolean; run: () => void }[] => {
    if (it.kind === 'choice') return it.options!.map((o) => ({ label: o.label, on: s[it.key!] === o.value, run: () => setSettings({ [it.key!]: o.value } as Partial<Settings>) }))
    if (it.kind === 'access') return [
      { label: 'Inverser les couleurs', toggle: true, on: s.invert, run: () => setSettings({ invert: !s.invert }) },
      { label: 'Contraste renforcé', toggle: true, on: s.contrast, run: () => setSettings({ contrast: !s.contrast }) },
    ]
    if (it.kind === 'exam') return s.exam
      ? [{ label: 'Quitter le mode examen', run: () => os.confirm('Quitter le mode examen ?', () => { setSettings({ exam: false }); setSub(null) }) }]
      : [{ label: 'Activer le mode examen', run: () => os.confirm('Toutes les données (scripts, listes, historique) seront effacées. Continuer ?', () => {
          const keep = { ...s, exam: true }
          resetAll(); clearVars(); setSettings(keep); setSub(null)
        }) }]
    return []
  }

  useKeys((ev) => {
    const r = resolve(ev, 'nav')
    if (sub) {
      const rows = subRows(sub.item)
      if (sub.item.kind === 'about') { if (r.action === 'back' || r.action === 'left' || r.action === 'ok') { setSub(null); return true } return true }
      if (r.action === 'up') setSub({ ...sub, sel: Math.max(0, sub.sel - 1) })
      else if (r.action === 'down') setSub({ ...sub, sel: Math.min(rows.length - 1, sub.sel + 1) })
      else if (r.action === 'ok' || r.action === 'exe') {
        rows[sub.sel]?.run()
        if (sub.item.kind === 'choice') setSub(null)
      } else if (r.action === 'back' || r.action === 'left') setSub(null)
      return true
    }
    const it = ITEMS[sel]
    if (r.action === 'up') { setSel(Math.max(0, sel - 1)); return true }
    if (r.action === 'down') { setSel(Math.min(ITEMS.length - 1, sel + 1)); return true }
    if (it.kind === 'slider' && (r.action === 'left' || r.action === 'right')) {
      setSettings({ brightness: Math.max(0.2, Math.min(1, Math.round((s.brightness + (r.action === 'right' ? 0.1 : -0.1)) * 10) / 10)) })
      return true
    }
    if (it.kind === 'digits' && (r.action === 'left' || r.action === 'right')) {
      setSettings({ digits: Math.max(1, Math.min(14, s.digits + (r.action === 'right' ? 1 : -1))) })
      return true
    }
    if (r.action === 'ok' || r.action === 'exe' || r.action === 'right') {
      if (it.kind === 'reset') {
        if (r.action !== 'right') os.confirm('Effacer toutes les données et rétablir les réglages par défaut ?', () => { resetAll(); clearVars(); setSettings({ ...{ angle: 'rad', format: 'dec', digits: 10, writing: 'natural', cplx: 'real', brightness: 1, sleep: 2, invert: false, contrast: false, pyFont: 'large', lang: 'fr', country: 'FR', exam: false } }); os.toast('Calculatrice réinitialisée') })
        return true
      }
      if (it.kind === 'digits') { os.prompt('Chiffres significatifs (1 à 14)', String(s.digits), (v) => { const n = parseInt(v, 10); if (n >= 1 && n <= 14) setSettings({ digits: n }); else os.toast('Valeur entre 1 et 14') }); return true }
      if (it.kind === 'slider') return true
      const rows = subRows(it)
      setSub({ item: it, sel: Math.max(0, rows.findIndex((x) => x.on && !x.toggle)) })
      return true
    }
    return false
  })

  if (sub) {
    const it = sub.item
    if (it.kind === 'about') {
      const used = (() => { let n = 0; try { for (let i = 0; i < localStorage.length; i++) { const k = localStorage.key(i)!; if (k.startsWith('lyra:')) n += (localStorage.getItem(k) || '').length } } catch { /* */ } return n })()
      return (
        <div className="scroll" ref={ref}>
          <div className="section-title">À propos</div>
          <div className="list">
            <Row value="Lyra OS">Système</Row>
            <Row value="1.0.0">Version</Row>
            <Row value={(navigator.language || 'fr').toUpperCase()}>Région</Row>
            <Row value={`${(used / 1024).toFixed(1)} ko`}>Mémoire utilisée</Row>
            <Row value="320 × 240">Écran</Row>
          </div>
          <div className="note">Lyra est une calculatrice graphique originale. Toutes ses applications fonctionnent hors ligne.</div>
        </div>
      )
    }
    const rows = subRows(it)
    return (
      <div className="scroll" ref={ref}>
        <div className="section-title">{it.label}</div>
        <div className="list">
          {rows.map((x, i) => (
            <Row key={x.label} selected={i === sub.sel} value={x.toggle ? <span className={'toggle' + (x.on ? ' on' : '')} /> : <span className={'radio' + (x.on ? ' on' : '')} />}>
              {x.label}
            </Row>
          ))}
        </div>
        {it.kind === 'exam' && <div className="note">{s.exam ? 'Le voyant du boîtier clignote tant que le mode examen est actif.' : "Le mode examen efface la mémoire et allume le voyant du boîtier."}</div>}
      </div>
    )
  }

  return (
    <div className="scroll" ref={ref}>
      <div className="list">
        {ITEMS.map((it, i) => {
          const value = it.kind === 'slider'
            ? <span className="slider"><i style={{ width: `${((s.brightness - 0.2) / 0.8) * 100}%` }} /><b style={{ left: `${((s.brightness - 0.2) / 0.8) * 100}%` }} /></span>
            : valueLabel(it, s)
          const cls = [it.gap ? 'first' : '', ITEMS[i + 1]?.gap || i === ITEMS.length - 1 ? 'last' : ''].join(' ')
          return (
            <Row key={it.label} style={it.gap ? { marginTop: 8 } : undefined} selected={i === sel} className={cls + (it.kind === 'reset' ? ' center' : '')} value={value} chevron={it.kind !== 'slider' && it.kind !== 'reset' && it.kind !== 'digits'}>
              {it.label}
            </Row>
          )
        })}
      </div>
    </div>
  )
}
