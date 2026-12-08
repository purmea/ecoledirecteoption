import { useSyncExternalStore } from 'react'

/** État partagé du bandeau de reconnexion : masqué (glissé vers le bas) et panneau ouvert. */
let state = { dismissed: false, open: false }
const subs = new Set<() => void>()
export const reauthUi = {
  get: () => state,
  set(patch: Partial<typeof state>) { state = { ...state, ...patch }; subs.forEach((f) => f()) },
  subscribe(f: () => void) { subs.add(f); return () => { subs.delete(f) } },
}
export const useReauthUi = () => useSyncExternalStore(reauthUi.subscribe, reauthUi.get)
