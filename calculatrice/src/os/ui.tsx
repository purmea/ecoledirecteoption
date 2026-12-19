// Composants d'interface partagés.
import { useEffect, useLayoutEffect, useRef, type ReactNode, type CSSProperties } from 'react'
import type { EditState } from './editing'

export function Tabs({ tabs, active, focused }: { tabs: string[]; active: number; focused: boolean }) {
  return (
    <div className={'tabs' + (focused ? ' focused' : '')}>
      {tabs.map((t, i) => (
        <div key={t} className={'tab' + (i === active ? ' on' : '')}>{t}</div>
      ))}
    </div>
  )
}

// Fait défiler le conteneur pour garder l'élément sélectionné visible
export function useKeepVisible(dep: unknown) {
  const ref = useRef<HTMLDivElement>(null)
  useLayoutEffect(() => {
    const box = ref.current
    if (!box) return
    const sel = box.querySelector('.sel, .cell-sel') as HTMLElement | null
    if (!sel) return
    const b = box.getBoundingClientRect(), s = sel.getBoundingClientRect()
    const scale = b.height / box.clientHeight || 1
    if (s.top < b.top) box.scrollTop -= (b.top - s.top) / scale + 2
    else if (s.bottom > b.bottom) box.scrollTop += (s.bottom - b.bottom) / scale + 2
    if (s.left < b.left) box.scrollLeft -= (b.left - s.left) / scale + 2
    else if (s.right > b.right) box.scrollLeft += (s.right - b.right) / scale + 2
  })
  // eslint-disable-next-line react-hooks/exhaustive-deps
  useEffect(() => {}, [dep])
  return ref
}

export function Row({ selected, children, className, style, chevron, value, onClick }: {
  selected?: boolean; children: ReactNode; className?: string; style?: CSSProperties; chevron?: boolean; value?: ReactNode; onClick?: () => void
}) {
  return (
    <div className={'row' + (selected ? ' sel' : '') + (className ? ' ' + className : '')} style={style} onClick={onClick}>
      <div className="row-label">{children}</div>
      {value != null && <div className="row-value">{value}</div>}
      {chevron && <svg className="chev" viewBox="0 0 8 12"><path d="M2 1.5 L6.5 6 L2 10.5" /></svg>}
    </div>
  )
}

export function Button({ selected, children, onClick, wide }: { selected?: boolean; children: ReactNode; onClick?: () => void; wide?: boolean }) {
  return <div className={'btn' + (selected ? ' sel' : '') + (wide ? ' wide' : '')} onClick={onClick}>{children}</div>
}

export function EditLine({ state, className, placeholder, prefix }: { state: EditState; className?: string; placeholder?: string; prefix?: ReactNode }) {
  const ref = useRef<HTMLDivElement>(null)
  useLayoutEffect(() => {
    const box = ref.current
    const caret = box?.querySelector('.caret') as HTMLElement | null
    if (!box || !caret) return
    const left = caret.offsetLeft
    if (left < box.scrollLeft + 4) box.scrollLeft = Math.max(0, left - 20)
    else if (left > box.scrollLeft + box.clientWidth - 8) box.scrollLeft = left - box.clientWidth + 24
  })
  const t = state.text
  return (
    <div ref={ref} className={'editline ' + (className ?? '')}>
      {prefix}
      <span className="ed-text">{pretty(t.slice(0, state.cursor))}</span>
      <span className="caret" />
      <span className="ed-text">{pretty(t.slice(state.cursor))}</span>
      {!t && placeholder && <span className="ed-ph">{placeholder}</span>}
    </div>
  )
}
export const pretty = (s: string) => s.replace(/-/g, '−').replace(/\*/g, '×')

export function Popup({ title, children, className }: { title?: string; children: ReactNode; className?: string }) {
  return (
    <div className="overlay">
      <div className={'popup ' + (className ?? '')}>
        {title && <div className="popup-title">{title}</div>}
        {children}
      </div>
    </div>
  )
}

export function Banner({ children }: { children: ReactNode }) {
  return <div className="banner">{children}</div>
}

export function Empty({ children }: { children: ReactNode }) {
  return <div className="empty">{children}</div>
}
