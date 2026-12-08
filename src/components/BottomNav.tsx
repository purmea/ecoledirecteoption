import { useRef, useState, type CSSProperties, type PointerEvent as RPE } from 'react'
import type { Route } from '../hooks/useHashRoute'
import { Icon, type IconName } from './Icon'
import { haptic } from '../fx'

const items: { route: Route; label: string; icon: IconName }[] = [
  { route: 'accueil', label: 'Accueil', icon: 'home' },
  { route: 'notes', label: 'Notes', icon: 'chart' },
  { route: 'planning', label: 'Planning', icon: 'calendar' },
  { route: 'devoirs', label: 'Devoirs', icon: 'book' },
  { route: 'messages', label: 'Messages', icon: 'mail' },
  // Réglages : visible seulement quand on y est (accès depuis le menu de l'emploi du temps).
  { route: 'profil', label: 'Réglages', icon: 'gear' },
]

export function BottomNav({ current, badges }: { current: Route; badges: Partial<Record<Route, number>> }) {
  const inSettings = current === 'profil' || current === 'reglages'
  const n = inSettings ? items.length : items.length - 1
  const active = Math.max(0, items.findIndex((it) => it.route === current || (it.route === 'profil' && current === 'reglages')))
  // Glisser le doigt le long de la barre : la bulle suit, et au lâcher on va sur l'onglet le plus proche
  const ref = useRef<HTMLElement>(null)
  const [drag, setDrag] = useState<number | null>(null)
  const start = useRef<{ x: number; moved: boolean } | null>(null)
  const at = (x: number) => {
    const r = ref.current!.getBoundingClientRect()
    return Math.max(0, Math.min(n - 1, ((x - r.left) / r.width) * n - 0.5))
  }
  const down = (e: RPE) => { start.current = { x: e.clientX, moved: false } }
  const move = (e: RPE) => {
    const s = start.current
    if (!s) return
    if (!s.moved && Math.abs(e.clientX - s.x) > 8) { s.moved = true; ref.current!.setPointerCapture(e.pointerId) }
    if (s.moved) setDrag(at(e.clientX))
  }
  const up = () => {
    const s = start.current
    start.current = null
    if (!s?.moved || drag === null) { setDrag(null); return }
    const target = items[Math.round(drag)]
    setDrag(null)
    if (target && target.route !== current) { haptic(6); location.hash = `#/${target.route}` }
  }
  const shown = drag !== null ? Math.round(drag) : active
  return (
    <nav ref={ref} className={`nav ${drag !== null ? 'dragging' : ''}`} aria-label="Navigation principale" style={{ '--n': n, '--i': drag ?? active } as CSSProperties}
      onPointerDown={down} onPointerMove={move} onPointerUp={up} onPointerCancel={up}
      onClickCapture={(e) => { if (start.current?.moved) e.preventDefault() }}>
      <span className="nav-pill" aria-hidden="true" />
      {items.map((it) => (
        <a key={it.route} draggable={false} href={`#/${it.route}`} className={`nav-item ${it.route === 'profil' ? `nav-extra ${inSettings ? 'in' : ''}` : ''}`}
          aria-hidden={it.route === 'profil' && !inSettings ? true : undefined} tabIndex={it.route === 'profil' && !inSettings ? -1 : undefined} onClick={() => haptic(6)}
          data-lit={drag !== null && items.indexOf(it) === shown ? '' : undefined}
          aria-current={current === it.route || (it.route === 'profil' && current === 'reglages') ? 'page' : undefined}>
          <span className="nav-icon">
            <Icon name={it.icon} size={26} />
            {(badges[it.route] ?? 0) > 0 && (it.route === 'devoirs'
              ? <span className="badge count" role="img" aria-label={`${badges[it.route]} devoir${badges[it.route]! > 1 ? 's' : ''} à faire pour le prochain jour`}>{badges[it.route]}</span>
              : <span className="badge" role="img" aria-label={`${badges[it.route]} non lus`} />)}
          </span>
          <span>{it.label}</span>
        </a>
      ))}
    </nav>
  )
}
