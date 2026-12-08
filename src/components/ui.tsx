import { useRef, useState, type CSSProperties, type PointerEvent as ReactPointerEvent, type ReactNode } from 'react'

export function SectionTitle({ children, meta }: { children: ReactNode; meta?: ReactNode }) {
  return (
    <div className="section-title">
      <h2>{children}</h2>
      {meta && <span>{meta}</span>}
    </div>
  )
}

export function PageHeader({ title, subtitle }: { title: string; subtitle?: string }) {
  return (
    <header className="page-header">
      <h1>{title}</h1>
      {subtitle && <p className="subtitle">{subtitle}</p>}
    </header>
  )
}

export function Empty({ children }: { children: ReactNode }) {
  return <p className="empty">{children}</p>
}

export function Segmented<T extends string>({ value, options, onChange, label, wrap = false }: {
  value: T
  options: readonly (readonly [T, string])[]
  onChange: (v: T) => void
  label: string
  /** Plusieurs lignes (3 par ligne) quand il y a beaucoup de choix */
  wrap?: boolean
}) {
  const found = options.findIndex(([k]) => k === value)
  const index = Math.max(0, found)
  const ref = useRef<HTMLDivElement>(null)
  const n = options.length
  // Beaucoup de choix → une seule barre sur plusieurs lignes (3 par ligne)
  const cols = !wrap || n <= 4 ? n : 3
  const rows = Math.ceil(n / cols)
  const [drag, setDrag] = useState<{ c: number; r: number } | null>(null) // position du curseur, en cases
  const at = (x: number, y: number) => {
    const b = ref.current!.getBoundingClientRect()
    const c = Math.max(0, Math.min(cols - 1, ((x - b.left - 3) / (b.width - 6)) * cols - 0.5))
    const r = Math.max(0, Math.min(rows - 1, ((y - b.top - 3) / (b.height - 6)) * rows - 0.5))
    return { c, r }
  }
  const cellOf = (p: { c: number; r: number }) => Math.min(n - 1, Math.round(p.r) * cols + Math.round(p.c))
  const start = (e: ReactPointerEvent) => {
    ref.current!.setPointerCapture(e.pointerId)
    setDrag(at(e.clientX, e.clientY))
  }
  const move = (e: ReactPointerEvent) => { if (drag !== null) setDrag(at(e.clientX, e.clientY)) }
  const end = () => {
    if (drag === null) return
    const k = options[cellOf(drag)][0]
    setDrag(null)
    if (k !== value) onChange(k)
  }
  const pos = drag ?? { c: index % cols, r: Math.floor(index / cols) }
  const shown = drag !== null ? cellOf(drag) : found
  return (
    <div className={`tabs seg ${rows > 1 ? 'multi' : ''} ${drag !== null ? 'dragging' : ''} ${found < 0 && drag === null ? 'none' : ''}`} role="tablist" aria-label={label} ref={ref}
      onPointerDown={start} onPointerMove={move} onPointerUp={end} onPointerCancel={end}
      style={{ '--n': cols, '--rows': rows, '--pos': pos.c, '--row': pos.r } as CSSProperties}>
      <span className="seg-thumb" aria-hidden="true" />
      {options.map(([k, text], i) => (
        <button key={k} role="tab" aria-selected={value === k} className={shown === i ? 'lit' : ''}
          onClick={(e) => e.preventDefault()} onKeyDown={(e) => { if (e.key === 'Enter' || e.key === ' ') onChange(k) }}>{text}</button>
      ))}
    </div>
  )
}
