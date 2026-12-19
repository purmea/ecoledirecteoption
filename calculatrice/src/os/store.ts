// Réglages globaux + persistance locale.
import { useEffect, useRef, useState, useSyncExternalStore } from 'react'
import type { Ctx, Val } from '../math/evaluate'
import type { FmtOpts } from '../math/format'

export interface Settings {
  angle: 'rad' | 'deg' | 'grad'
  format: 'dec' | 'sci' | 'eng'
  digits: number
  writing: 'natural' | 'linear'
  cplx: 'real' | 'alg' | 'exp'
  brightness: number // 0.2 .. 1
  sleep: number // minutes, 0 = jamais
  invert: boolean
  contrast: boolean
  pyFont: 'large' | 'small'
  lang: 'fr'
  country: 'FR' | 'BE' | 'CH' | 'CA' | 'WW'
  exam: boolean
}
export const DEFAULTS: Settings = {
  angle: 'rad', format: 'dec', digits: 10, writing: 'natural', cplx: 'real', brightness: 1, sleep: 2,
  invert: false, contrast: false, pyFont: 'large', lang: 'fr', country: 'FR', exam: false,
}
const KEY = 'lyra:settings'
let settings: Settings = (() => {
  try { return { ...DEFAULTS, ...JSON.parse(localStorage.getItem(KEY) || '{}') } } catch { return { ...DEFAULTS } }
})()
const listeners = new Set<() => void>()
export function getSettings() { return settings }
export function setSettings(p: Partial<Settings>) {
  settings = { ...settings, ...p }
  try { localStorage.setItem(KEY, JSON.stringify(settings)) } catch { /* */ }
  listeners.forEach((l) => l())
}
export function useSettings(): Settings {
  return useSyncExternalStore((l) => { listeners.add(l); return () => listeners.delete(l) }, () => settings)
}
export function fmtOpts(s: Settings): FmtOpts {
  return { format: s.format, digits: s.digits, cplx: s.cplx, angle: s.angle }
}

// Variables partagées (stockées avec →)
const VKEY = 'lyra:vars'
export const vars: Record<string, Val> = (() => {
  try {
    const raw = JSON.parse(localStorage.getItem(VKEY) || '{}')
    // les rationnels exacts (bigint) ne sont pas sérialisables : on restaure en approché
    const out: Record<string, Val> = {}
    for (const k in raw) out[k] = raw[k]
    return out
  } catch { return {} }
})()
export function saveVars() {
  try {
    localStorage.setItem(VKEY, JSON.stringify(vars, (_k, v) => (typeof v === 'bigint' ? undefined : v), 0).replace(/"ex":2/g, '"ex":0'))
  } catch { /* */ }
}
export function clearVars() { for (const k in vars) delete vars[k]; saveVars() }

export function makeCtx(s: Settings, extra?: Partial<Ctx>): Ctx {
  return { angle: s.angle, cplx: s.cplx, vars, ...extra }
}

// État persistant d'une application
export function usePersistent<T>(key: string, init: T | (() => T)): [T, (v: T | ((p: T) => T)) => void] {
  const [v, setV] = useState<T>(() => {
    try {
      const raw = localStorage.getItem('lyra:' + key)
      if (raw != null) return JSON.parse(raw)
    } catch { /* */ }
    return typeof init === 'function' ? (init as () => T)() : init
  })
  const first = useRef(true)
  useEffect(() => {
    if (first.current) { first.current = false; return }
    try { localStorage.setItem('lyra:' + key, JSON.stringify(v)) } catch { /* */ }
  }, [key, v])
  return [v, setV]
}

export function resetAll() {
  try {
    const keep: string[] = []
    for (let i = 0; i < localStorage.length; i++) { const k = localStorage.key(i)!; if (k.startsWith('lyra:')) keep.push(k) }
    keep.forEach((k) => localStorage.removeItem(k))
  } catch { /* stockage indisponible */ }
}
