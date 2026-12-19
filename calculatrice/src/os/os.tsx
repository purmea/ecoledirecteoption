// Noyau : contexte du système, envoi des touches, menus et fenêtres.
import { createContext, useContext, useLayoutEffect, useRef, type ReactNode } from 'react'
import type { KeyEvent, Alpha } from './keys'

export type Handler = (ev: KeyEvent) => boolean

export interface MenuItem {
  label: ReactNode
  hint?: ReactNode
  insert?: string
  children?: MenuItem[]
  run?: () => void
}
export interface MenuSpec { title: string; items: MenuItem[]; onInsert?: (text: string) => void }

export interface OS {
  openMenu(m: MenuSpec): void
  toast(msg: string): void
  confirm(msg: string, onYes: () => void): void
  prompt(title: string, initial: string, onDone: (v: string) => void): void
  goHome(): void
  openApp(id: string): void
  handler: { current: Handler | null }
  setTitle(t: string | null): void
  mods: { shift: boolean; alpha: Alpha }
}

export const OSContext = createContext<OS>(null as unknown as OS)
export const useOS = () => useContext(OSContext)

// Enregistre le gestionnaire de touches de l'application affichée
export function useKeys(fn: Handler) {
  const os = useOS()
  const ref = useRef(fn)
  ref.current = fn
  useLayoutEffect(() => {
    const h: Handler = (ev) => ref.current(ev)
    os.handler.current = h
    return () => { if (os.handler.current === h) os.handler.current = null }
  }, [os])
}
