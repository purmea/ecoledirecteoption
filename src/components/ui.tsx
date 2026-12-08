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

export function Segmented<T extends string>({ value, options, onChange, label }: {
  value: T
  options: readonly (readonly [T, string])[]
  onChange: (v: T) => void
  label: string
}) {
  const found = options.findIndex(([k]) => k === value)
  const index = Math.max(0, found)
  const ref = useRef<HTMLDivElement>(null)
  const [drag, setDrag] = useState<number | null>(null) // position du curseur, en « cases » (0 … n-1)
  const n = options.length
  const at = (x: number) => {
    const r = ref.current!.getBoundingClientRect()
    return Math.max(0, Math.min(n - 1, ((x - r.left - 3) / (r.width - 6)) * n - 0.5))
  }
  const start = (e: ReactPointerEvent) => {
    ref.current!.setPointerCapture(e.pointerId)
    setDrag(at(e.clientX))
  }
  const move = (e: ReactPointerEvent) => { if (drag !== null) setDrag(at(e.clientX)) }
  const end = () => {
    if (drag === null) return
    const k = options[Math.round(drag)][0]
    setDrag(null)
    if (k !== value) onChange(k)
  }
  const pos = drag ?? index
  const shown = drag !== null ? Math.round(drag) : found
  return (
    <div className={`tabs seg ${drag !== null ? 'dragging' : ''} ${found < 0 && drag === null ? 'none' : ''}`} role="tablist" aria-label={label} ref={ref}
      onPointerDown={start} onPointerMove={move} onPointerUp={end} onPointerCancel={end}
      style={{ '--n': n, '--pos': pos } as CSSProperties}>
      <span className="seg-thumb" aria-hidden="true" />
      {options.map(([k, text], i) => (
        <button key={k} role="tab" aria-selected={value === k} className={shown === i ? 'lit' : ''}
          onClick={(e) => e.preventDefault()} onKeyDown={(e) => { if (e.key === 'Enter' || e.key === ' ') onChange(k) }}>{text}</button>
      ))}
    </div>
  )
}
